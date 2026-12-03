#pragma once
#include <atomic>
#include <QObject>
#include <QString>

class AudioExtractor : public QObject {
  Q_OBJECT
public:
  explicit AudioExtractor(const QString &ffmpegPath, QObject *parent = nullptr);

  bool extract(const QString &videoPath, const QString &outputWavPath);
  void cancel();
  // Optional shared flag (owned by the caller) checked alongside cancel().
  void setCancelFlag(const std::atomic<bool> *flag) { m_cancelFlag = flag; }

signals:
  void progress(int percent);
  void finished(const QString &wavPath);
  void failed(const QString &error);
  void logMessage(const QString &msg);

private:
  double probeDurationSeconds(const QString &videoPath) const;

  QString m_ffmpegPath;
  bool isCancelled() const {
    return m_cancelled || (m_cancelFlag && m_cancelFlag->load());
  }
  std::atomic<bool> m_cancelled{false};
  const std::atomic<bool> *m_cancelFlag = nullptr;
};
