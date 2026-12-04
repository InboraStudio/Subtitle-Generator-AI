#pragma once
#include <atomic>
#include <QObject>
#include <QString>
#include <QStringList>

struct TranscriptSegment {
  int index = 0;
  qint64 startMs = 0;
  qint64 endMs = 0;
  QString text;
};

class TranscriptionEngine : public QObject {
  Q_OBJECT
public:
  explicit TranscriptionEngine(QObject *parent = nullptr);
  ~TranscriptionEngine();

  // useGpu=false keeps inference on the CPU and, in builds with dynamic
  // backends, never loads the GPU backend (or the graphics driver) at all.
  bool loadModel(const QString &modelPath, bool useGpu = true);
  bool transcribe(const QString &wavPath, QList<TranscriptSegment> &outSegments,
                  const QString &language = "auto", bool fastMode = false);
  void cancel();
  // Optional shared flag (owned by the caller) checked alongside cancel().
  void setCancelFlag(const std::atomic<bool> *flag) { m_cancelFlag = flag; }

  // Per-user, writable model folder outside the build/install tree, so
  // rebuilding or `make clean` never deletes downloaded models.
  static QString userModelsDir();
  // Read-only models bundled next to the executable (see CMake install()).
  static QString bundledModelsDir();
  static QStringList discoverModels(const QString &modelsDir);
  // Models from userModelsDir() then bundledModelsDir(); first name wins.
  static QStringList discoverModels();
  static QString modelTier(const QString &modelPath);

  // A marker file exists while a model runs on the GPU. A broken graphics
  // driver can take the whole process down (no error to catch), so finding
  // the marker at startup means the last run crashed there. Returns true
  // once and removes the marker.
  static bool takeGpuCrashMarker();
  bool isModelLoaded() const;
  void unloadModel();

signals:
  void progress(int percent);
  void segmentReady(const TranscriptSegment &segment);
  void logMessage(const QString &msg);

private:
  void releaseGpuMarker();

  void *m_ctx = nullptr;
  bool m_holdsGpuMarker = false;
  bool isCancelled() const {
    return m_cancelled || (m_cancelFlag && m_cancelFlag->load());
  }
  std::atomic<bool> m_cancelled{false};
  const std::atomic<bool> *m_cancelFlag = nullptr;
};
