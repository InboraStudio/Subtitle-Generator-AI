#pragma once
#include "Job.h"
#include <QObject>
#include <QRunnable>
#include <atomic>
#include <memory>


class ProcessingWorker : public QObject, public QRunnable {
  Q_OBJECT
public:
  // cancelFlag is shared with BatchProcessor, which sets it on Stop / quit.
  explicit ProcessingWorker(const Job &job,
                            std::shared_ptr<std::atomic<bool>> cancelFlag,
                            QObject *parent = nullptr);
  void run() override;

signals:
  void progress(int jobId, int percent, const QString &stage);
  void finished(int jobId, const QString &outputPath);
  void failed(int jobId, const QString &error);

private:
  bool extractAudio(const QString &tempWav);
  bool transcribe(const QString &wavPath, QStringList &segments);
  bool translate(QStringList &segments);
  bool writeSrt(const QStringList &segments);
  bool embedSubtitles();

  Job m_job;
  bool cancelled() const { return m_cancelFlag && m_cancelFlag->load(); }
  std::shared_ptr<std::atomic<bool>> m_cancelFlag;
};
