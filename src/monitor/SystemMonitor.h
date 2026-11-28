#pragma once
#include <QObject>
#include <QString>
#include <QTimer>
#include <atomic>

struct SystemStats {
  double cpuPercent = 0.0;
  double ramPercent = 0.0;
  double gpuPercent = 0.0;
  qint64 ramUsedMB = 0;
  qint64 ramTotalMB = 0;
  bool gpuAvailable = false;
  QString gpuName;
};

class SystemMonitor : public QObject {
  Q_OBJECT
public:
  explicit SystemMonitor(QObject *parent = nullptr);
  ~SystemMonitor();

  void startPolling(int intervalMs = 1000);
  void stopPolling();
  SystemStats currentStats() const;

signals:
  void statsUpdated(const SystemStats &stats);

private slots:
  void poll();

private:
  double queryCpu();
  double queryRam(qint64 &usedMB, qint64 &totalMB);
  double queryGpu(bool &available, QString &name);

  QTimer m_timer;
  SystemStats m_current;
  bool m_gpuInitialized = false;
  QString m_gpuName;

#ifdef Q_OS_WIN
  void *m_cpuQuery = nullptr;
  void *m_cpuCounter = nullptr;
  // Dynamic NVML for GPU utilisation (loaded at runtime from the NVIDIA driver,
  // no CUDA Toolkit or compile-time SDK needed).
  void *m_nvmlLib = nullptr;
  void *m_nvmlDevice = nullptr;
  void *m_nvmlGetUtilRates = nullptr;
#else
  // Previous CPU tick sample (/proc/stat on Linux, host_statistics on
  // macOS), so CPU load is a delta between polls.
  quint64 m_prevIdle = 0;
  quint64 m_prevTotal = 0;
#endif
#ifdef Q_OS_LINUX
  // sysfs node exposing GPU utilisation (amdgpu/i915)
  QString m_gpuBusyPath;
#endif
};
