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
#include <QSlider>

#ifdef NCNN_AVAILABLE
#include <ncnn/net.h>
#include <ncnn/mat.h>
#endif

// C++ 标准库
#include <vector>
#include <string>
using namespace std::string_literals;
#include <sstream>
#include <fstream>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/time.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

struct Target {
    float x, y, w, h;
    int type;
    float confidence;
    float objectness;
    float classscore;
};

class VideoWidget : public QWidget {
    Q_OBJECT

public:
    explicit VideoWidget(QWidget *parent = nullptr);
    ~VideoWidget();

    void setImage(const QImage &image);
    void clear();

    // 设置目标检测结果（边界框）
    void setDetectionBoxes(const std::vector<Target> &boxes);
    void clearDetections();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QImage m_image;
    std::vector<Target> m_detectionBoxes;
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
    void onConfidenceSliderChanged(int value);

private:
    bool openFile(const QString &path);
    void closeFile();
    AVFrame *decodeFrame();
    QImage frameToImage(const AVFrame *frame);
    std::vector<Target> runInference(AVFrame *frame, float confThreshold);

    QWidget *m_centralWidget;
    QVBoxLayout *m_layout;
    
    QWidget *m_inputWidget;
    QHBoxLayout *m_inputLayout;
    QLineEdit *m_addressInput;
    QPushButton *m_openButton;
    
    QPushButton *m_playPauseButton;
    VideoWidget *m_videoWidget;
    QLabel *m_statusLabel;

    // 置信度阈值滑杆
    QSlider *m_confidenceSlider;
    QLabel *m_confidenceLabel;
    float m_confidenceThreshold;

    // FFmpeg 上下文
    AVFormatContext *m_formatContext;
    AVCodecContext *m_codecContext;
    SwsContext *m_swsContext, *m_inferSws;
    int m_videoStreamIndex;
    std::pair<int,int> m_inferSwsSize;

    // 播放控制
    QTimer *m_frameTimer;
    bool m_isPlaying;
    bool m_isPaused;
    int64_t m_frameStartTime;
    int m_frameCount;

    // NCNN 目标检测
#ifdef NCNN_AVAILABLE
    ncnn::Net m_net;
    bool m_isModelLoaded = false;
    double m_scale;
    std::pair<int, int> m_inputSize; // 模型输入尺寸 (W, H)
    std::string m_inName, m_outName;
#else
    bool m_isModelLoaded = false;
    double m_scale;
    std::pair<int, int> m_inputSize; // 模型输入尺寸 (W, H)
#endif
};

#endif // MAINWINDOW_H
