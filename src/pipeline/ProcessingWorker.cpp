#include "ProcessingWorker.h"
#include "../core/AudioExtractor.h"
#include "../core/FfmpegLocator.h"
#include "../core/SubtitleWriter.h"
#include "../core/TranscriptionEngine.h"
#include "../core/TranslationEngine.h"
#include "../core/VideoEmbedder.h"
#include "../logging/Logger.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QThread>

QAtomicInt Job::s_idCounter(1);

ProcessingWorker::ProcessingWorker(
    const Job &job, std::shared_ptr<std::atomic<bool>> cancelFlag,
    QObject *parent)
    : QObject(parent), QRunnable(), m_job(job),
      m_cancelFlag(std::move(cancelFlag)) {
  setAutoDelete(false);
}

void ProcessingWorker::run() {
  LOG_INFO(QString("Starting job #%1: %2")
               .arg(m_job.id)
               .arg(QFileInfo(m_job.inputPath).fileName()));

  QString tempDir =
      QStandardPaths::writableLocation(QStandardPaths::TempLocation) +
      "/SubtitleGeneratorAI";
  QDir().mkpath(tempDir);

  QString tempWav = QString("%1/job_%2_%3.wav")
                        .arg(tempDir)
                        .arg(QCoreApplication::applicationPid())
                        .arg(m_job.id);

  // Preflight: transcoding and (optional) embedding both need ffmpeg. Fail
  // fast with an actionable message instead of a cryptic mid-pipeline error.
  if (!FfmpegLocator::isAvailable()) {
    emit failed(m_job.id, FfmpegLocator::installHint());
    LOG_ERROR("FFmpeg not found. " + FfmpegLocator::installHint());
    return;
  }

  emit progress(m_job.id, 1, "Extracting audio");
  if (!extractAudio(tempWav))
    return;
  if (cancelled()) {
    QFile::remove(tempWav);
    emit failed(m_job.id, "Cancelled");
    return;
  }

  emit progress(m_job.id, 5, "Transcribing");
  QStringList srtLines;
  QList<TranscriptSegment> segments;
  {
    TranscriptionEngine engine;
    engine.setCancelFlag(m_cancelFlag.get());
    connect(&engine, &TranscriptionEngine::logMessage,
            [](const QString &msg) { LOG_INFO(msg); });
    connect(&engine, &TranscriptionEngine::progress, [this](int p) {
      emit progress(m_job.id, 5 + p * 80 / 100, "Transcribing");
    });
    if (!engine.loadModel(m_job.modelPath, m_job.useGpu)) {
      emit failed(m_job.id, "Could not load transcription model");
      QFile::remove(tempWav);
      return;
    }
    if (!engine.transcribe(tempWav, segments, m_job.sourceLanguage,
                           m_job.fastMode)) {
      emit failed(m_job.id, cancelled() ? "Cancelled" : "Transcription failed");
      QFile::remove(tempWav);
      return;
    }
  }

  if (cancelled()) {
    QFile::remove(tempWav);
    emit failed(m_job.id, "Cancelled");
    return;
  }

  if (m_job.enableTranslation && !m_job.targetLanguage.isEmpty()) {
    emit progress(m_job.id, 86, "Translating");
    TranslationEngine translator;
    translator.setCancelFlag(m_cancelFlag.get());
    if (!m_job.translationEndpoint.isEmpty())
      translator.setEndpoint(m_job.translationEndpoint);
    connect(&translator, &TranslationEngine::logMessage,
            [](const QString &msg) { LOG_INFO(msg); });
    translator.translate(segments, m_job.sourceLanguage, m_job.targetLanguage);
    if (cancelled()) {
      QFile::remove(tempWav);
      emit failed(m_job.id, "Cancelled");
      return;
    }
  }

  emit progress(m_job.id, 88, "Writing SRT");
  {
    SubtitleWriter writer;
    connect(&writer, &SubtitleWriter::logMessage,
            [](const QString &msg) { LOG_INFO(msg); });
    if (!writer.writeSrt(segments, m_job.outputSrtPath)) {
      emit failed(m_job.id,
                  QString("Failed to write SRT: %1").arg(m_job.outputSrtPath));
      QFile::remove(tempWav);
      return;
    }
  }

  if (m_job.embedSubtitles && !m_job.outputVideoPath.isEmpty()) {
    VideoEmbedder embedder(FfmpegLocator::ffmpegPath());
    embedder.setCancelFlag(m_cancelFlag.get());
    connect(&embedder, &VideoEmbedder::logMessage,
            [](const QString &msg) { LOG_INFO(msg); });
    connect(&embedder, &VideoEmbedder::progress, [this](int p) {
      emit progress(m_job.id, 90 + p * 9 / 100, "Embedding");
    });
    QString embedError;
    connect(&embedder, &VideoEmbedder::failed,
            [&embedError](const QString &err) { embedError = err; });

    emit progress(m_job.id, 90, "Embedding Hard Subtitles");
    const bool embedded =
        embedder.embed(m_job.inputPath, m_job.outputSrtPath,
                       m_job.outputVideoPath, m_job, EmbedMode::HardSub);
    if (!embedded) {
      // The SRT is already written; say so, so the user knows what they have.
      if (embedError.isEmpty())
        embedError = "FFmpeg embed failed";
      const QString msg =
          QString("Subtitles saved to %1, but burning them into the video "
                  "failed: %2")
              .arg(QFileInfo(m_job.outputSrtPath).fileName(), embedError);
      LOG_ERROR(QString("Job #%1: %2").arg(m_job.id).arg(msg));
      QFile::remove(tempWav);
      emit failed(m_job.id, msg);
      return;
    }
  }

  QFile::remove(tempWav);
  emit progress(m_job.id, 100, "Complete");
  emit finished(m_job.id, m_job.outputSrtPath);
  LOG_INFO(QString("Job #%1 finished").arg(m_job.id));
}

bool ProcessingWorker::extractAudio(const QString &tempWav) {
  AudioExtractor extractor(FfmpegLocator::ffmpegPath());
  extractor.setCancelFlag(m_cancelFlag.get());
  connect(&extractor, &AudioExtractor::logMessage,
          [](const QString &msg) { LOG_INFO(msg); });
  connect(&extractor, &AudioExtractor::progress, [this](int p) {
    // Extraction is fast (hundreds of times realtime), so it only gets the
    // 1-5% slice; transcription dominates wall time and gets 5-85%.
    emit progress(m_job.id, 1 + p * 4 / 100, "Extracting audio");
  });

  // Capture the detailed reason so the user sees *why* it failed instead of a
  // generic message.
  QString errorReason;
  connect(&extractor, &AudioExtractor::failed,
          [&errorReason](const QString &err) { errorReason = err; });

  if (!extractor.extract(m_job.inputPath, tempWav)) {
    if (errorReason.isEmpty())
      errorReason = "Audio extraction failed";
    LOG_ERROR(QString("Job #%1: %2").arg(m_job.id).arg(errorReason));
    emit failed(m_job.id, errorReason);
    return false;
  }
  return true;
}
