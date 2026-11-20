#ifndef PEAKSCREATOR_H
#define PEAKSCREATOR_H

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QObject>
#include <QVector>

class PeaksCreator : public QObject {
    Q_OBJECT
public:
    explicit PeaksCreator(QObject* parent = nullptr);
    void setFileName(const QString& path);
    void getPeaks();

signals:
    void peaksReady(QVector<double> samples);

private slots:
    void onBufferReady();
    void onFinished();
    void onError();

private:
    void loadAudioFile();
    void loadPeaksFromFile();
    void savePeaksToFile();
    double bufferLevel(const QAudioBuffer& buffer) const;

    QAudioDecoder* m_decoder;
    QVector<double> m_bufferPeaks;
    QVector<double> m_samples;

    QString m_peaksDir;
    QString m_peaksFile;
    QString m_fileName;
};

#endif // PEAKSCREATOR_H
