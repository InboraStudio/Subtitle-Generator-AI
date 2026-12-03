#include "VideoEmbedder.h"
#include "FfmpegLocator.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

VideoEmbedder::VideoEmbedder(const QString &ffmpegPath, QObject *parent)
    : QObject(parent), m_ffmpegPath(ffmpegPath) {}

// Media duration in seconds via ffprobe, or a negative value if unknown.
// Used only to turn FFmpeg's "time=" output into a real progress percentage.
static double probeDurationSeconds(const QString &videoPath) {
  const QString ffprobe = FfmpegLocator::ffprobePath();
  if (ffprobe.isEmpty())
    return -1.0;
  QProcess proc;
  proc.start(ffprobe, {"-v", "error", "-show_entries", "format=duration",
                       "-of", "default=noprint_wrappers=1:nokey=1", videoPath});
  if (!proc.waitForStarted(3000))
    return -1.0;
  if (!proc.waitForFinished(15000)) {
    proc.kill();
    proc.waitForFinished(2000);
    return -1.0;
  }
  bool ok = false;
  const double seconds =
      QString::fromLocal8Bit(proc.readAllStandardOutput()).trimmed().toDouble(&ok);
  return ok ? seconds : -1.0;
}

bool VideoEmbedder::embed(const QString &videoPath, const QString &srtPath,
                          const QString &outputPath, const Job &job,
                          EmbedMode mode) {
  m_cancelled = false;
  emit logMessage(QString("Embedding subtitles [%1]: %2")
                      .arg(mode == EmbedMode::HardSub ? "hard" : "soft")
                      .arg(QFileInfo(videoPath).fileName()));

  if (m_ffmpegPath.isEmpty()) {
    emit failed("FFmpeg executable not found. " + FfmpegLocator::installHint());
    return false;
  }
  if (!QFileInfo::exists(srtPath)) {
    emit failed(QString("Subtitle file not found: %1").arg(srtPath));
    return false;
  }

  QDir().mkpath(QFileInfo(outputPath).absolutePath());

  // The subtitles filter takes a path inside a filter graph, where ':', '\',
  // '\'' , ',' and '[' all need multi-level escaping. Rather than escape the
  // user's path (which breaks on names like "Don't stop.mp4"), copy the SRT to
  // a temp file with a plain name and run FFmpeg from that folder.
  const QString tempDir =
      QStandardPaths::writableLocation(QStandardPaths::TempLocation) +
      "/SubtitleGeneratorAI";
  QDir().mkpath(tempDir);
  // Job ids restart at 1 in every process: include the PID so two running
  // copies of the app don't overwrite each other's temp files.
  const QString tempSrtName = QString("embed_%1_%2.srt")
                                  .arg(QCoreApplication::applicationPid())
                                  .arg(job.id);
  const QString tempSrt = tempDir + "/" + tempSrtName;
  QFile::remove(tempSrt);
  if (!QFile::copy(srtPath, tempSrt)) {
    emit failed(QString("Could not prepare subtitle file for embedding: %1")
                    .arg(tempSrt));
    return false;
  }

  QStringList args;
  args << "-hide_banner" << "-y" << "-i" << QDir::toNativeSeparators(videoPath);

  if (mode == EmbedMode::HardSub) {
    // Applying FFmpeg force_style for the subtitle aesthetic options
    // ASS colours are &HAABBGGRR, while the UI stores RRGGBB.
    const QString rgb = job.fontColorHex.rightJustified(6, '0').right(6);
    const QString bgr = rgb.mid(4, 2) + rgb.mid(2, 2) + rgb.mid(0, 2);
    QString forceStyle = QString("Fontname=%1,Fontsize=%2,PrimaryColour=&H00%3&"
                                 ",Outline=%4,Alignment=%5")
                             .arg(job.fontName)
                             .arg(job.fontSize)
                             .arg(bgr)
                             .arg(job.outlineThickness)
                             .arg(job.alignment);

    // Map only the first video stream and any audio. "-map 0" also pulls in
    // data tracks (phone/camera metadata, timecode), font attachments and
    // bitmap subtitles (PGS/VobSub) that the MP4 muxer rejects, which made
    // burning fail on many longer recordings.
    args << "-map" << "0:v:0" << "-map" << "0:a?";
    args << "-vf"
         << QString("subtitles=%1:force_style='%2'").arg(tempSrtName, forceStyle)
                // libx264 + yuv420p rejects odd frame sizes (e.g. 1080x1351):
                // round down to even dimensions.
                + ",scale=trunc(iw/2)*2:trunc(ih/2)*2";
    // yuv420p keeps the result playable everywhere (10-bit/4:4:4 sources would
    // otherwise produce High 10 / High 4:4:4 H.264 that many players refuse).
    args << "-c:v" << "libx264" << "-crf" << "18" << "-preset" << "medium"
         << "-pix_fmt" << "yuv420p";
    args << "-c:a" << "aac" << "-b:a" << "192k";
  } else {
    args << "-i" << tempSrtName;
    args << "-map" << "0:v:0" << "-map" << "0:a?" << "-map" << "1:0";
    args << "-c:v" << "copy" << "-c:a" << "aac" << "-b:a" << "192k";
    args << "-c:s" << "mov_text";
  }

  args << "-movflags" << "+faststart";
  args << QDir::toNativeSeparators(outputPath);

  const double totalSeconds = probeDurationSeconds(videoPath);

  QProcess proc;
  proc.setWorkingDirectory(tempDir);
  proc.setProcessChannelMode(QProcess::MergedChannels);
  proc.start(m_ffmpegPath, args);

  if (!proc.waitForStarted(5000)) {
    QFile::remove(tempSrt);
    emit failed(QString("FFmpeg failed to start: %1").arg(proc.errorString()));
    return false;
  }

  emit progress(1);

  static const QRegularExpression timeRe(
      QStringLiteral("time=(\\d+):(\\d+):(\\d+(?:\\.\\d+)?)"));
  QString outputTail;
  int lastPct = -1;

  auto consume = [&](const QString &chunk) {
    if (chunk.isEmpty())
      return;
    outputTail = (outputTail + chunk).right(4000);
    if (totalSeconds <= 0)
      return;
    double lastSeconds = -1.0;
    auto it = timeRe.globalMatch(chunk);
    while (it.hasNext()) {
      const QRegularExpressionMatch m = it.next();
      lastSeconds = m.captured(1).toDouble() * 3600.0 +
                    m.captured(2).toDouble() * 60.0 + m.captured(3).toDouble();
    }
    if (lastSeconds >= 0.0) {
      const int pct =
          qBound(1, static_cast<int>(lastSeconds / totalSeconds * 100.0), 99);
      if (pct != lastPct) {
        lastPct = pct;
        emit progress(pct);
      }
    }
  };

  while (proc.state() == QProcess::Running) {
    if (isCancelled()) {
      proc.kill();
      proc.waitForFinished(2000);
      QFile::remove(tempSrt);
      QFile::remove(outputPath);
      emit failed("Embedding cancelled");
      return false;
    }
    proc.waitForReadyRead(300);
    consume(QString::fromLocal8Bit(proc.readAll()));
  }
  consume(QString::fromLocal8Bit(proc.readAll()));
  QFile::remove(tempSrt);

  if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
    // The last few lines of FFmpeg's output carry the actual reason.
    QStringList lines = outputTail.trimmed().split(QRegularExpression("[\r\n]+"),
                                                   Qt::SkipEmptyParts);
    while (lines.size() > 4)
      lines.removeFirst();
    for (QString &l : lines)
      l = l.trimmed();
    const QString reason = lines.isEmpty() ? proc.errorString()
                                           : lines.join('\n').right(500);
    QFile::remove(outputPath); // don't leave a truncated, unplayable file
    emit logMessage(reason);
    emit failed(QString("FFmpeg embed failed (code %1): %2")
                    .arg(proc.exitCode())
                    .arg(reason));
    return false;
  }

  const QFileInfo out(outputPath);
  if (!out.exists() || out.size() == 0) {
    emit failed("FFmpeg finished but produced no output video");
    return false;
  }

  emit progress(100);
  emit finished(outputPath);
  emit logMessage(
      QString("Embedding complete: %1").arg(QFileInfo(outputPath).fileName()));
  return true;
}

void VideoEmbedder::cancel() { m_cancelled = true; }
