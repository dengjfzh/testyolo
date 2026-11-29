#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>
#include <QTimer>
#include <QImage>

// C++ 标准库
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/time.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

class VideoWidget : public QWidget {
    Q_OBJECT

public:
    explicit VideoWidget(QWidget *parent = nullptr);
    ~VideoWidget();

    void setImage(const QImage &image);
    void clear();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QImage m_image;
};

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onOpenButtonClicked();
    void onPlayPauseButtonClicked();
    void onFrameTimer();

private:
    bool openFile(const QString &path);
    void closeFile();
    AVFrame *decodeFrame();
    QImage frameToImage(const AVFrame *frame);

    QWidget *m_centralWidget;
    QVBoxLayout *m_layout;
    
    QWidget *m_inputWidget;
    QHBoxLayout *m_inputLayout;
    QLineEdit *m_addressInput;
    QPushButton *m_openButton;
    
    QPushButton *m_playPauseButton;
    VideoWidget *m_videoWidget;
    QLabel *m_statusLabel;
    
    // FFmpeg 上下文
    AVFormatContext *m_formatContext;
    AVCodecContext *m_codecContext;
    SwsContext *m_swsContext;
    int m_videoStreamIndex;
    
    // 播放控制
    QTimer *m_frameTimer;
    bool m_isPlaying;
    bool m_isPaused;
    int64_t m_frameStartTime;
    int m_frameCount;
};

#endif // MAINWINDOW_H
