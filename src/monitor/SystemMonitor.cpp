#include "SystemMonitor.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <dxgi.h>
#include <pdh.h>
#include <psapi.h>
#else
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStringList>
#endif

#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <sys/sysctl.h>
#endif

SystemMonitor::SystemMonitor(QObject *parent) : QObject(parent) {
  connect(&m_timer, &QTimer::timeout, this, &SystemMonitor::poll);

#ifdef Q_OS_WIN
  PDH_HQUERY query = nullptr;
  PDH_HCOUNTER counter = nullptr;
  PdhOpenQuery(nullptr, 0, &query);
  PdhAddEnglishCounterW(query, L"\\Processor(_Total)\\% Processor Time", 0,
                        &counter);
  PdhCollectQueryData(query);
  m_cpuQuery = query;
  m_cpuCounter = counter;
#else
  // Prime the CPU tick delta
  queryCpu();
#endif
}

SystemMonitor::~SystemMonitor() {
  stopPolling();
#ifdef Q_OS_WIN
  if (m_cpuQuery)
    PdhCloseQuery(static_cast<PDH_HQUERY>(m_cpuQuery));
  if (m_nvmlLib) {
    auto shutdown = reinterpret_cast<int (*)()>(
        GetProcAddress(static_cast<HMODULE>(m_nvmlLib), "nvmlShutdown"));
    if (shutdown)
      shutdown();
    FreeLibrary(static_cast<HMODULE>(m_nvmlLib));
  }
#endif
}

void SystemMonitor::startPolling(int intervalMs) { m_timer.start(intervalMs); }

void SystemMonitor::stopPolling() { m_timer.stop(); }

SystemStats SystemMonitor::currentStats() const { return m_current; }

void SystemMonitor::poll() {
  m_current.cpuPercent = queryCpu();
  m_current.ramPercent = queryRam(m_current.ramUsedMB, m_current.ramTotalMB);
  m_current.gpuPercent = queryGpu(m_current.gpuAvailable, m_current.gpuName);
  emit statsUpdated(m_current);
}

#ifdef Q_OS_LINUX
namespace {

QByteArray readFirstLine(const QString &path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
    return {};
  return f.readLine().trimmed();
}

// Market name for the card, resolved once via lspci
QString friendlyGpuName(const QString &devicePath) {
  const QByteArray uevent = [&] {
    QFile f(devicePath + "/uevent");
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  }();

  QString driver = QStringLiteral("gpu");
  QString pciId;
  for (const QByteArray &line : uevent.split('\n')) {
    if (line.startsWith("DRIVER="))
      driver = QString::fromLatin1(line.mid(7)).trimmed();
    else if (line.startsWith("PCI_ID="))
      pciId = QString::fromLatin1(line.mid(7)).trimmed();
  }

  if (!pciId.isEmpty()) {
    QProcess lspci;
    lspci.start("lspci", {"-mm", "-d", pciId});
    if (lspci.waitForFinished(1500) && lspci.exitCode() == 0) {
      // -mm quotes each field: slot class "Vendor" "Device" ...
      const QString out = QString::fromLocal8Bit(lspci.readAllStandardOutput());
      const QStringList parts = out.split('"');
      if (parts.size() >= 6) {
        // "die codename [market name]"
        const QString device = parts.at(5);
        const int open = device.lastIndexOf('[');
        const int close = device.lastIndexOf(']');
        if (open >= 0 && close > open)
          return device.mid(open + 1, close - open - 1);
        return device;
      }
    }
  }
  return QStringLiteral("GPU (%1)").arg(driver);
}

} // namespace
#endif

double SystemMonitor::queryCpu() {
#ifdef Q_OS_WIN
  if (!m_cpuQuery || !m_cpuCounter)
    return 0.0;

  PdhCollectQueryData(static_cast<PDH_HQUERY>(m_cpuQuery));
  PDH_FMT_COUNTERVALUE val;
  if (PdhGetFormattedCounterValue(static_cast<PDH_HCOUNTER>(m_cpuCounter),
                                  PDH_FMT_DOUBLE, nullptr,
                                  &val) == ERROR_SUCCESS)
    return qBound(0.0, val.doubleValue, 100.0);
  return 0.0;
#elif defined(Q_OS_LINUX)
  // "cpu  user nice system idle iowait irq softirq steal ..."
  const QByteArray line = readFirstLine(QStringLiteral("/proc/stat"));
  if (!line.startsWith("cpu "))
    return 0.0;

  const QList<QByteArray> f = line.simplified().split(' ');
  if (f.size() < 5)
    return 0.0;

  quint64 total = 0;
  for (int i = 1; i < f.size(); ++i)
    total += f.at(i).toULongLong();
  // idle + iowait count as not-busy.
  const quint64 idle = f.at(4).toULongLong() +
                       (f.size() > 5 ? f.at(5).toULongLong() : 0);

  const quint64 dTotal = total - m_prevTotal;
  const quint64 dIdle = idle - m_prevIdle;
  m_prevTotal = total;
  m_prevIdle = idle;

  if (dTotal == 0)
    return m_current.cpuPercent;
  return qBound(0.0, 100.0 * (dTotal - dIdle) / dTotal, 100.0);
#elif defined(Q_OS_MACOS)
  host_cpu_load_info_data_t load;
  mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
  if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO,
                      reinterpret_cast<host_info_t>(&load),
                      &count) != KERN_SUCCESS)
    return 0.0;

  quint64 total = 0;
  for (int i = 0; i < CPU_STATE_MAX; ++i)
    total += load.cpu_ticks[i];
  const quint64 idle = load.cpu_ticks[CPU_STATE_IDLE];

  const quint64 dTotal = total - m_prevTotal;
  const quint64 dIdle = idle - m_prevIdle;
  m_prevTotal = total;
  m_prevIdle = idle;

  if (dTotal == 0)
    return m_current.cpuPercent;
  return qBound(0.0, 100.0 * (dTotal - dIdle) / dTotal, 100.0);
#else
  return 0.0;
#endif
}

double SystemMonitor::queryRam(qint64 &usedMB, qint64 &totalMB) {
#ifdef Q_OS_WIN
  MEMORYSTATUSEX ms;
  ms.dwLength = sizeof(ms);
  if (!GlobalMemoryStatusEx(&ms))
    return 0.0;

  totalMB = static_cast<qint64>(ms.ullTotalPhys / (1024 * 1024));
  qint64 freeMB = static_cast<qint64>(ms.ullAvailPhys / (1024 * 1024));
  usedMB = totalMB - freeMB;
  return (totalMB > 0) ? 100.0 * usedMB / totalMB : 0.0;
#elif defined(Q_OS_LINUX)
  QFile f(QStringLiteral("/proc/meminfo"));
  if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
    return 0.0;

  qint64 totalKB = 0, availKB = 0;
  forever {
    const QByteArray line = f.readLine();
    if (line.isEmpty())
      break;
    if (line.startsWith("MemTotal:"))
      totalKB = line.mid(9).simplified().split(' ').value(0).toLongLong();
    else if (line.startsWith("MemAvailable:"))
      availKB = line.mid(13).simplified().split(' ').value(0).toLongLong();
    if (totalKB && availKB)
      break;
  }
  if (totalKB <= 0)
    return 0.0;

  totalMB = totalKB / 1024;
  usedMB = (totalKB - availKB) / 1024;
  return qBound(0.0, 100.0 * usedMB / totalMB, 100.0);
#elif defined(Q_OS_MACOS)
  quint64 memsize = 0;
  size_t len = sizeof(memsize);
  if (sysctlbyname("hw.memsize", &memsize, &len, nullptr, 0) != 0 ||
      memsize == 0)
    return 0.0;

  vm_statistics64_data_t vm;
  mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
  if (host_statistics64(mach_host_self(), HOST_VM_INFO64,
                        reinterpret_cast<host_info64_t>(&vm),
                        &count) != KERN_SUCCESS)
    return 0.0;

  // Activity Monitor's "Memory Used": app memory + wired + compressed
  const quint64 usedPages = quint64(vm.internal_page_count) -
                            vm.purgeable_count + vm.wire_count +
                            vm.compressor_page_count;
  totalMB = static_cast<qint64>(memsize / (1024 * 1024));
  usedMB = static_cast<qint64>(usedPages * vm_kernel_page_size / (1024 * 1024));
  return qBound(0.0, 100.0 * usedMB / totalMB, 100.0);
#else
  return 0.0;
#endif
}

double SystemMonitor::queryGpu(bool &available, QString &name) {
  available = false;
  name.clear();

#ifdef Q_OS_WIN
  // --- One-time GPU detection via DXGI (works for any GPU, no SDK needed) ---
  if (!m_gpuInitialized) {
    m_gpuInitialized = true;

    IDXGIFactory1 *factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1),
                                     reinterpret_cast<void **>(&factory)))) {
      // On laptops the integrated GPU is often adapter 0, so pick the
      // hardware adapter with the most dedicated VRAM (the discrete card).
      IDXGIAdapter1 *adapter = nullptr;
      SIZE_T bestVram = 0;
      for (UINT i = 0;
           factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
        DXGI_ADAPTER_DESC1 desc;
        if (SUCCEEDED(adapter->GetDesc1(&desc)) &&
            !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) &&
            desc.VendorId != 0x1414 /* Microsoft Basic Render Driver */) {
          if (m_gpuName.isEmpty() || desc.DedicatedVideoMemory > bestVram) {
            bestVram = desc.DedicatedVideoMemory;
            m_gpuName = QString::fromWCharArray(desc.Description);
          }
        }
        adapter->Release();
        adapter = nullptr;
      }
      factory->Release();
    }

    // --- Try loading NVML at runtime for utilisation (ships with every NVIDIA
    //     driver; no CUDA Toolkit or compile-time SDK needed) ---
    if (!m_gpuName.isEmpty()) {
      HMODULE nvml = LoadLibraryW(L"nvml.dll");
      if (nvml) {
        auto nvmlInit =
            reinterpret_cast<int (*)()>(GetProcAddress(nvml, "nvmlInit_v2"));
        if (nvmlInit && nvmlInit() == 0) {
          m_nvmlLib = nvml;
          auto getHandle =
              reinterpret_cast<int (*)(unsigned int, void **)>(
                  GetProcAddress(nvml, "nvmlDeviceGetHandleByIndex_v2"));
          m_nvmlGetUtilRates = reinterpret_cast<void *>(
              GetProcAddress(nvml, "nvmlDeviceGetUtilizationRates"));
          if (getHandle)
            getHandle(0, &m_nvmlDevice);
        } else {
          FreeLibrary(nvml);
        }
      }
    }
  }

  if (m_gpuName.isEmpty())
    return 0.0;

  available = true;
  name = m_gpuName;

  // Query live utilisation via NVML when available (NVIDIA only).
  if (m_nvmlDevice && m_nvmlGetUtilRates) {
    struct {
      unsigned int gpu;
      unsigned int memory;
    } util = {};
    auto fn =
        reinterpret_cast<int (*)(void *, decltype(&util))>(m_nvmlGetUtilRates);
    if (fn(m_nvmlDevice, &util) == 0)
      return static_cast<double>(util.gpu);
  }
  return 0.0;
#elif defined(Q_OS_LINUX)
  if (!m_gpuInitialized) {
    m_gpuInitialized = true;
    const QStringList cards =
        QDir(QStringLiteral("/sys/class/drm"))
            .entryList({QStringLiteral("card[0-9]*")}, QDir::Dirs);
    for (const QString &card : cards) {
      // Skip the per-connector nodes (card1-DP-1 etc.)
      if (card.contains('-'))
        continue;
      const QString dev = QStringLiteral("/sys/class/drm/") + card + "/device";
      const QString busy = dev + "/gpu_busy_percent";
      if (QFile::exists(busy)) {
        m_gpuBusyPath = busy;
        m_gpuName = friendlyGpuName(dev);
        break;
      }
    }
  }

  if (m_gpuBusyPath.isEmpty())
    return 0.0;

  const QByteArray val = readFirstLine(m_gpuBusyPath);
  if (val.isEmpty())
    return 0.0;

  bool ok = false;
  const double pct = val.toDouble(&ok);
  if (!ok)
    return 0.0;

  available = true;
  name = m_gpuName;
  return qBound(0.0, pct, 100.0);
#elif defined(Q_OS_MACOS)
  // The GPU driver (AGXAccelerator on Apple Silicon) publishes live counters
  // in its IORegistry "PerformanceStatistics" dictionary; no root needed.
  io_iterator_t iter = IO_OBJECT_NULL;
  if (IOServiceGetMatchingServices(kIOMainPortDefault,
                                   IOServiceMatching("IOAccelerator"),
                                   &iter) != KERN_SUCCESS)
    return 0.0;

  double pct = -1.0;
  io_registry_entry_t entry;
  while (pct < 0.0 && (entry = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
    CFMutableDictionaryRef props = nullptr;
    if (IORegistryEntryCreateCFProperties(entry, &props, kCFAllocatorDefault,
                                          0) == KERN_SUCCESS &&
        props) {
      const auto stats = static_cast<CFDictionaryRef>(
          CFDictionaryGetValue(props, CFSTR("PerformanceStatistics")));
      if (stats && CFGetTypeID(stats) == CFDictionaryGetTypeID()) {
        const auto util = static_cast<CFNumberRef>(
            CFDictionaryGetValue(stats, CFSTR("Device Utilization %")));
        int value = 0;
        if (util && CFGetTypeID(util) == CFNumberGetTypeID() &&
            CFNumberGetValue(util, kCFNumberIntType, &value))
          pct = value;
      }

      if (pct >= 0.0 && m_gpuName.isEmpty()) {
        const auto model = static_cast<CFStringRef>(
            CFDictionaryGetValue(props, CFSTR("model")));
        if (model && CFGetTypeID(model) == CFStringGetTypeID()) {
          char buf[128];
          if (CFStringGetCString(model, buf, sizeof(buf),
                                 kCFStringEncodingUTF8))
            m_gpuName = QString::fromUtf8(buf);
        }
        if (m_gpuName.isEmpty())
          m_gpuName = QStringLiteral("Apple GPU");
      }
      CFRelease(props);
    }
    IOObjectRelease(entry);
  }
  IOObjectRelease(iter);

  if (pct < 0.0)
    return 0.0;

  available = true;
  name = m_gpuName;
  return qBound(0.0, pct, 100.0);
#else
  return 0.0;
#endif
}
