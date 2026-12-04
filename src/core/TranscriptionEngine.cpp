#include "TranscriptionEngine.h"
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLibrary>
#include <QMutex>
#include <QSet>
#include <QStandardPaths>
#include <QThread>
#include <mutex>

#ifdef WHISPER_AVAILABLE
#include "ggml-backend.h"
#include "whisper.h"
#endif

#ifdef WHISPER_AVAILABLE
namespace {
// whisper_init_from_file_with_params() opens the path with a narrow
// std::ifstream, which on Windows (MinGW builds) goes through the ANSI code
// page: a model under a user folder such as C:/Users/<non-ASCII name>/...
// could not be opened. Read the file through QFile instead, which uses the
// native Unicode file APIs on every platform.
whisper_context *initFromQFile(const QString &path,
                               whisper_context_params params) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return nullptr;

  whisper_model_loader loader = {};
  loader.context = &file;
  loader.read = [](void *ctx, void *output, size_t size) -> size_t {
    const qint64 n = static_cast<QFile *>(ctx)->read(
        static_cast<char *>(output), static_cast<qint64>(size));
    return n > 0 ? static_cast<size_t>(n) : 0;
  };
  loader.eof = [](void *ctx) { return static_cast<QFile *>(ctx)->atEnd(); };
  loader.close = [](void *ctx) { static_cast<QFile *>(ctx)->close(); };
  return whisper_init_with_params(&loader, params);
}

#ifdef GGML_DYNAMIC_BACKENDS
// ggml's backends are separate libraries next to the executable (AppImage:
// usr/lib). Loading them ourselves instead of ggml_backend_load_all() lets
// the GPU backend stay unloaded when GPU inference is off.
#ifdef Q_OS_WIN
const char *kLibPrefix = "ggml-";
const char *kLibSuffix = ".dll";
#else
const char *kLibPrefix = "libggml-";
const char *kLibSuffix = ".so";
#endif

QStringList backendDirs() {
  const QString app = QCoreApplication::applicationDirPath();
  return {app, QDir::cleanPath(app + "/../lib")};
}

bool loadBackendFile(const QString &path) {
  return ggml_backend_load(
             QDir::toNativeSeparators(path).toUtf8().constData()) != nullptr;
}

// One ggml-cpu-<variant> library exists per x86 generation (sse42, haswell,
// skylakex...). Each reports a score: 0 if this CPU lacks its instructions,
// higher the more of them it uses. Load the best; the others are never run.
// Returns the chosen file name, or an empty string if none could be loaded.
QString loadCpuBackend() {
  static std::once_flag once;
  static QString chosen;
  std::call_once(once, [] {
    int bestScore = 0;
    QString bestPath;
    for (const QString &dir : backendDirs()) {
      const QFileInfoList files = QDir(dir).entryInfoList(
          {QString("%1cpu-*%2").arg(kLibPrefix, kLibSuffix)}, QDir::Files);
      for (const QFileInfo &fi : files) {
        QLibrary lib(fi.absoluteFilePath());
        if (!lib.load())
          continue;
        using ScoreFn = int (*)();
        auto score = reinterpret_cast<ScoreFn>(lib.resolve("ggml_backend_score"));
        const int s = score ? score() : 0;
        lib.unload();
        if (s > bestScore) {
          bestScore = s;
          bestPath = fi.absoluteFilePath();
        }
      }
      if (!bestPath.isEmpty())
        break;
    }
    if (bestPath.isEmpty()) {
      // Single generic CPU library (no variants built).
      for (const QString &dir : backendDirs()) {
        const QString p = dir + "/" + kLibPrefix + "cpu" + kLibSuffix;
        if (QFileInfo::exists(p)) {
          bestPath = p;
          break;
        }
      }
    }
    if (!bestPath.isEmpty() && loadBackendFile(bestPath))
      chosen = QFileInfo(bestPath).fileName();
  });
  return chosen;
}

// Loads whichever GPU backend this build shipped. Returns its file name, or an
// empty string if there is none.
QString loadGpuBackend() {
  static std::once_flag once;
  static QString chosen;
  std::call_once(once, [] {
    for (const char *name : {"vulkan", "cuda", "hip"}) {
      for (const QString &dir : backendDirs()) {
        const QString p = dir + "/" + kLibPrefix + name + kLibSuffix;
        if (QFileInfo::exists(p)) {
          if (loadBackendFile(p))
            chosen = QFileInfo(p).fileName();
          return;
        }
      }
    }
  });
  return chosen;
}
#endif // GGML_DYNAMIC_BACKENDS
} // namespace
#endif // WHISPER_AVAILABLE

namespace {
QString gpuMarkerPath() {
  return QStandardPaths::writableLocation(
             QStandardPaths::AppLocalDataLocation) +
         "/gpu-in-use.marker";
}
// Parallel jobs share one marker: it exists while any of them uses the GPU.
QMutex g_gpuMarkerMutex;
int g_gpuMarkerUsers = 0;
} // namespace

bool TranscriptionEngine::takeGpuCrashMarker() {
  QMutexLocker lock(&g_gpuMarkerMutex);
  if (g_gpuMarkerUsers > 0 || !QFileInfo::exists(gpuMarkerPath()))
    return false;
  QFile::remove(gpuMarkerPath());
  return true;
}

void TranscriptionEngine::releaseGpuMarker() {
  if (!m_holdsGpuMarker)
    return;
  m_holdsGpuMarker = false;
  QMutexLocker lock(&g_gpuMarkerMutex);
  if (--g_gpuMarkerUsers == 0)
    QFile::remove(gpuMarkerPath());
}

TranscriptionEngine::TranscriptionEngine(QObject *parent) : QObject(parent) {}

TranscriptionEngine::~TranscriptionEngine() { unloadModel(); }

bool TranscriptionEngine::isModelLoaded() const { return m_ctx != nullptr; }

void TranscriptionEngine::unloadModel() {
#ifdef WHISPER_AVAILABLE
  if (m_ctx) {
    whisper_free(static_cast<whisper_context *>(m_ctx));
    m_ctx = nullptr;
  }
#endif
  releaseGpuMarker();
}

bool TranscriptionEngine::loadModel(const QString &modelPath, bool useGpu) {
  unloadModel();
  emit logMessage(
      QString("Loading model: %1").arg(QFileInfo(modelPath).fileName()));

#ifdef WHISPER_AVAILABLE
  if (!QFileInfo::exists(modelPath)) {
    emit logMessage(QString("ERROR: Model file not found: %1").arg(modelPath));
    return false;
  }

  if (useGpu) {
    // Set before the GPU backend or driver is touched: if the driver crashes
    // the process, the next start finds the marker and switches to the CPU.
    QMutexLocker lock(&g_gpuMarkerMutex);
    if (g_gpuMarkerUsers++ == 0) {
      QDir().mkpath(QFileInfo(gpuMarkerPath()).absolutePath());
      QFile marker(gpuMarkerPath());
      if (marker.open(QIODevice::WriteOnly))
        marker.write(modelPath.toUtf8());
    }
    m_holdsGpuMarker = true;
  }

#ifdef GGML_DYNAMIC_BACKENDS
  const QString cpuLib = loadCpuBackend();
  if (cpuLib.isEmpty()) {
    emit logMessage("ERROR: No usable CPU backend (ggml-cpu library) found "
                    "next to the application - reinstall it");
    releaseGpuMarker();
    return false;
  }
  emit logMessage("CPU backend: " + cpuLib);
  if (useGpu) {
    const QString gpuLib = loadGpuBackend();
    if (!gpuLib.isEmpty())
      emit logMessage("GPU backend: " + gpuLib);
  }
#endif

  whisper_context_params cparams = whisper_context_default_params();
  cparams.use_gpu = useGpu;
  m_ctx = initFromQFile(modelPath, cparams);
  bool gpuFailed = false;
  if (!m_ctx && useGpu) {
    emit logMessage("Failed to load model - retrying without GPU");
    gpuFailed = true;
    cparams.use_gpu = false;
    m_ctx = initFromQFile(modelPath, cparams);
  }
  if (!m_ctx) {
    emit logMessage("ERROR: Could not load whisper model");
    releaseGpuMarker();
    return false;
  }
  if (!cparams.use_gpu)
    releaseGpuMarker();
  emit logMessage("Model loaded successfully");

  // Report what ggml actually found, not what was requested: users with a
  // GPU need to see whether this build can use it.
  // Same rule as whisper_backend_init_gpu() with gpu_device = 0: the first
  // GPU or iGPU in ggml's order (the Vulkan backend lists discrete cards
  // first), so the name logged is the device actually used.
  QString gpuDevice;
  if (cparams.use_gpu) {
    for (size_t i = 0; i < ggml_backend_dev_count(); ++i) {
      ggml_backend_dev_t dev = ggml_backend_dev_get(i);
      const auto type = ggml_backend_dev_type(dev);
      if (type == GGML_BACKEND_DEVICE_TYPE_GPU ||
          type == GGML_BACKEND_DEVICE_TYPE_IGPU) {
        gpuDevice = QString("%1 (%2)").arg(
            QString::fromUtf8(ggml_backend_dev_description(dev)),
            QString::fromUtf8(ggml_backend_dev_name(dev)));
        break;
      }
    }
  }
  if (!useGpu) {
    emit logMessage("Inference: CPU (GPU turned off in Settings)");
  } else if (gpuFailed) {
    emit logMessage("Inference: CPU (GPU initialisation failed)");
  } else if (!gpuDevice.isEmpty()) {
    emit logMessage("Inference: GPU - " + gpuDevice);
  } else {
    releaseGpuMarker();
#if defined(GPU_BACKEND_CUDA) || defined(GPU_BACKEND_VULKAN) ||                \
    defined(GPU_BACKEND_HIP) || defined(__APPLE__)
    emit logMessage("Inference: CPU (no compatible GPU found - update your "
                    "graphics driver)");
#else
    emit logMessage("Inference: CPU (this build has no GPU backend)");
#endif
  }
  return true;
#else
  Q_UNUSED(useGpu);
  emit logMessage("WARNING: whisper.cpp not compiled in - using stub output");
  m_ctx = reinterpret_cast<void *>(0x1);
  return true;
#endif
}

bool TranscriptionEngine::transcribe(const QString &wavPath,
                                     QList<TranscriptSegment> &outSegments,
                                     const QString &language, bool fastMode) {
  m_cancelled = false;

  if (!m_ctx) {
    emit logMessage("ERROR: No model loaded");
    return false;
  }

  emit logMessage(QString("Transcribing: %1 [lang=%2, fast=%3]")
                      .arg(QFileInfo(wavPath).fileName())
                      .arg(language)
                      .arg(fastMode ? "yes" : "no"));

#ifdef WHISPER_AVAILABLE
  QFile f(wavPath);
  if (!f.open(QIODevice::ReadOnly)) {
    emit logMessage("ERROR: Cannot open WAV file");
    return false;
  }
  QByteArray data = f.readAll();
  f.close();

  const int headerSize = 44;
  if (data.size() <= headerSize) {
    emit logMessage("ERROR: WAV file too small");
    return false;
  }

  // The rest of this is not needed since we read int16_t below

  const int16_t *raw16 = reinterpret_cast<const int16_t *>(data.constData() + headerSize);
  int nSamples16 = (data.size() - headerSize) / sizeof(int16_t);

  std::vector<float> pcmf32(nSamples16);
  for (int i = 0; i < nSamples16; i++)
    pcmf32[i] = static_cast<float>(raw16[i]) / 32768.0f;

  whisper_full_params wparams = whisper_full_default_params(
      fastMode ? WHISPER_SAMPLING_GREEDY : WHISPER_SAMPLING_BEAM_SEARCH);

  wparams.print_progress = false;
  wparams.print_realtime = false;
  wparams.print_special = false;
  wparams.translate = false;
  // Must outlive whisper_full(), which reads wparams.language
  // English-only (.en) models cannot detect languages; asking them to guess
  // yields a near-random language tag, so pin them to English.
  const bool englishOnly =
      !whisper_is_multilingual(static_cast<whisper_context *>(m_ctx));
  const QByteArray languageBytes =
      englishOnly ? QByteArray("en") : language.toLocal8Bit();
  wparams.language =
      (!englishOnly && (language == "auto" || language.isEmpty()))
          ? nullptr
          : languageBytes.constData();
  wparams.n_threads = qMax(1, QThread::idealThreadCount() - 1);
  wparams.beam_search.beam_size = fastMode ? 1 : 5;
  // Report progress while whisper_full() runs; it invokes the callback on
  // this thread, so emitting directly is safe.
  wparams.progress_callback = [](whisper_context *, whisper_state *,
                                 int percent, void *userData) {
    emit static_cast<TranscriptionEngine *>(userData)->progress(percent);
  };
  wparams.progress_callback_user_data = this;
  // Lets Stop / quitting interrupt a long transcription.
  wparams.abort_callback = [](void *userData) {
    return static_cast<TranscriptionEngine *>(userData)->isCancelled();
  };
  wparams.abort_callback_user_data = this;

  whisper_context *ctx = static_cast<whisper_context *>(m_ctx);
  if (whisper_full(ctx, wparams, pcmf32.data(), pcmf32.size()) != 0) {
    emit logMessage(isCancelled() ? "Transcription cancelled"
                                  : "ERROR: whisper_full failed");
    return false;
  }

  int nSeg = whisper_full_n_segments(ctx);
  for (int i = 0; i < nSeg; i++) {
    if (isCancelled())
      return false;
    TranscriptSegment seg;
    seg.index = i + 1;
    seg.startMs = whisper_full_get_segment_t0(ctx, i) * 10;
    seg.endMs = whisper_full_get_segment_t1(ctx, i) * 10;
    seg.text =
        QString::fromUtf8(whisper_full_get_segment_text(ctx, i)).trimmed();
    outSegments.append(seg);
    emit segmentReady(seg);
  }

  emit progress(100);
  emit logMessage(
      QString("Transcription complete: %1 segments").arg(outSegments.size()));
  return true;
#else
  TranscriptSegment stub;
  stub.index = 1;
  stub.startMs = 0;
  stub.endMs = 3000;
  stub.text = "[whisper.cpp not available - stub output]";
  outSegments.append(stub);
  emit progress(100);
  emit logMessage("Stub transcription complete (no whisper.cpp)");
  return true;
#endif
}

void TranscriptionEngine::cancel() { m_cancelled = true; }

QStringList TranscriptionEngine::discoverModels(const QString &modelsDir) {
  QStringList models;
  QDirIterator it(modelsDir, {"*.bin", "*.gguf"}, QDir::Files);
  while (it.hasNext())
    models.append(it.next());
  return models;
}

QString TranscriptionEngine::userModelsDir() {
  // e.g. ~/Library/Application Support/SubtitleGeneratorAI/models,
  // ~/.local/share/SubtitleGeneratorAI/models, %LOCALAPPDATA%/SubtitleGeneratorAI/models
  return QStandardPaths::writableLocation(
             QStandardPaths::GenericDataLocation) +
         "/" + QCoreApplication::applicationName() + "/models";
}

QString TranscriptionEngine::bundledModelsDir() {
  return QCoreApplication::applicationDirPath() + "/models";
}

QStringList TranscriptionEngine::discoverModels() {
  QStringList models;
  QSet<QString> seen;
  for (const QString &dir : {userModelsDir(), bundledModelsDir()}) {
    for (const QString &m : discoverModels(dir)) {
      const QString name = QFileInfo(m).fileName();
      if (!seen.contains(name)) {
        seen.insert(name);
        models.append(m);
      }
    }
  }
  return models;
}

QString TranscriptionEngine::modelTier(const QString &modelPath) {
  QString name = QFileInfo(modelPath).baseName().toLower();
  if (name.contains("tiny"))
    return "Fast";
  if (name.contains("base"))
    return "Fast";
  if (name.contains("small"))
    return "Balanced";
  if (name.contains("medium"))
    return "Accurate";
  if (name.contains("large"))
    return "Accurate";
  return "Unknown";
}
