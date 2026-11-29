#include "mainwindow.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QPainter>
#include <QUrl>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QBuffer>
#include <chrono>

// VideoWidget 实现
VideoWidget::VideoWidget(QWidget *parent) : QWidget(parent) {
    setMinimumSize(320, 240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, Qt::black);
    setPalette(pal);
}

VideoWidget::~VideoWidget() = default;

void VideoWidget::setImage(const QImage &image) {
    m_image = image;
    update();
}

void VideoWidget::clear() {
    m_image = QImage();
    update();
}

void VideoWidget::paintEvent(QPaintEvent *event) {
    QWidget::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    if (!m_image.isNull()) {
        QRect targetRect(0, 0, width(), height());
        painter.drawImage(targetRect, m_image.scaled(targetRect.size(), 
                    Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}

// MainWindow 实现
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_centralWidget(nullptr)
    , m_layout(nullptr)
    , m_inputWidget(nullptr)
    , m_inputLayout(nullptr)
    , m_addressInput(nullptr)
    , m_openButton(nullptr)
    , m_playPauseButton(nullptr)
    , m_videoWidget(nullptr)
    , m_statusLabel(nullptr)
    , m_formatContext(nullptr)
    , m_codecContext(nullptr)
    , m_swsContext(nullptr)
    , m_videoStreamIndex(-1)
    , m_frameTimer(nullptr)
    , m_isPlaying(false)
    , m_isPaused(false)
    , m_frameStartTime(0)
    , m_frameCount(0)
{
    setWindowTitle("视频播放器");
    resize(800, 600);
    
    // 创建中央部件
    m_centralWidget = new QWidget(this);
    setCentralWidget(m_centralWidget);
    
    m_layout = new QVBoxLayout(m_centralWidget);
    m_centralWidget->setLayout(m_layout);
    
    // 创建输入区域（地址栏 + 按钮）
    m_inputWidget = new QWidget(m_centralWidget);
    m_inputLayout = new QHBoxLayout(m_inputWidget);
    m_inputWidget->setLayout(m_inputLayout);
    
    // 地址输入栏 - 默认宽度容纳 64 个字符
    m_addressInput = new QLineEdit(m_inputWidget);
    QFont font = m_addressInput->font();
    QFontMetrics fm(font);
    int inputWidth = fm.horizontalAdvance("X") * 64;
    m_addressInput->setMinimumWidth(inputWidth);
    m_addressInput->setPlaceholderText("输入文件路径或 URL...");
    
    // 打开按钮
    m_openButton = new QPushButton("打开文件或 URL", m_inputWidget);
    connect(m_openButton, &QPushButton::clicked, this, &MainWindow::onOpenButtonClicked);
    
    m_inputLayout->addWidget(m_addressInput);
    m_inputLayout->addWidget(m_openButton);
    m_inputLayout->setStretch(0, 1);
    
    m_layout->addWidget(m_inputWidget);
    
    // 播放/暂停按钮（初始隐藏，打开文件后显示）
    m_playPauseButton = new QPushButton("播放", m_centralWidget);
    m_playPauseButton->setEnabled(false);
    m_playPauseButton->setVisible(false);
    connect(m_playPauseButton, &QPushButton::clicked, this, &MainWindow::onPlayPauseButtonClicked);
    m_layout->addWidget(m_playPauseButton);
    
    // 视频显示区域
    m_videoWidget = new VideoWidget(m_centralWidget);
    m_layout->addWidget(m_videoWidget, 1);
    
    // 状态标签
    m_statusLabel = new QLabel("就绪", m_centralWidget);
    m_layout->addWidget(m_statusLabel);
    
    // 创建定时器用于帧更新
    m_frameTimer = new QTimer(this);
    connect(m_frameTimer, &QTimer::timeout, this, &MainWindow::onFrameTimer);
    
    // 初始化 FFmpeg
    avformat_network_init();
}

MainWindow::~MainWindow() {
    closeFile();
    avformat_network_deinit();
}

void MainWindow::onOpenButtonClicked() {
    QString address = m_addressInput->text().trimmed();
    
    if (address.isEmpty()) {
        // 弹出文件选择对话框
        QString filePath = QFileDialog::getOpenFileName(this, "选择视频文件", "",
            "视频文件 (*.mp4 *.avi *.mkv *.mov *.wmv *.flv *.webm);;所有文件 (*)");
        
        if (!filePath.isEmpty()) {
            m_addressInput->setText(filePath);
            openFile(filePath);
        }
    } else {
        // 使用地址栏中的路径或 URL
        openFile(address);
    }
}

bool MainWindow::openFile(const QString &path) {
    closeFile();
    
    m_statusLabel->setText("正在打开：" + path);
    
    // 打开输入流
    m_formatContext = avformat_alloc_context();
    QByteArray pathBytes = path.toUtf8();
    
    int ret = avformat_open_input(&m_formatContext, pathBytes.constData(), nullptr, nullptr);
    if (ret < 0) {
        m_statusLabel->setText("无法打开文件：" + path);
        avformat_free_context(m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 读取流信息
    ret = avformat_find_stream_info(m_formatContext, nullptr);
    if (ret < 0) {
        m_statusLabel->setText("无法找到流信息");
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 查找视频流
    m_videoStreamIndex = -1;
    for (unsigned int i = 0; i < m_formatContext->nb_streams; i++) {
        if (m_formatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            m_videoStreamIndex = i;
            break;
        }
    }
    
    if (m_videoStreamIndex < 0) {
        m_statusLabel->setText("未找到视频流");
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 获取视频编解码器
    const AVCodecParameters *codecParams = m_formatContext->streams[m_videoStreamIndex]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(codecParams->codec_id);
    if (!codec) {
        m_statusLabel->setText("不支持的编解码器");
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 创建编解码器上下文
    m_codecContext = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(m_codecContext, codecParams);
    
    ret = avcodec_open2(m_codecContext, codec, nullptr);
    if (ret < 0) {
        m_statusLabel->setText("无法打开编解码器");
        avcodec_free_context(&m_codecContext);
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
        return false;
    }
    
    // 创建图像转换上下文（转换为 RGB32 格式）
    // AV_PIX_FMT_RGBA: R-G-B-A（红色在前），与 QImage::Format_ARGB32 的内存布局匹配
    // FFmpeg 的 AV_PIX_FMT_xRGB/xRGBA 系列使用 xRGB/xRGBA 字节序（R 在低地址）
    m_swsContext = sws_getContext(
        m_codecContext->width, m_codecContext->height, m_codecContext->pix_fmt,
        m_codecContext->width, m_codecContext->height, AV_PIX_FMT_BGRA,
        SWS_BILINEAR, nullptr, nullptr, nullptr
    );

    // 如果需要输出 RGB24（每像素 3 字节 BGR），可以改为：
    // m_swsContext = sws_getContext(..., AV_PIX_FMT_RGB24, ...);
    
    if (!m_swsContext) {
        m_statusLabel->setText("无法创建图像转换上下文");
        closeFile();
        return false;
    }
    
    // 更新 UI
    m_statusLabel->setText(QString("已加载：%1x%2 - %3")
        .arg(m_codecContext->width)
        .arg(m_codecContext->height)
        .arg(path));
    
    m_playPauseButton->setEnabled(true);
    m_playPauseButton->setVisible(true);
    m_playPauseButton->setText("播放");
    
    // 调整窗口大小以适应视频分辨率
    int videoWidth = m_codecContext->width;
    int videoHeight = m_codecContext->height;
    int windowHeight = 600;
    int windowWidth = videoWidth * windowHeight / videoHeight;
    if (windowWidth > 1200) {
        windowWidth = 1200;
        windowHeight = videoHeight * windowWidth / videoWidth;
    }
    resize(windowWidth, windowHeight + 150);
    
    return true;
}

void MainWindow::closeFile() {
    m_isPlaying = false;
    m_isPaused = false;
    m_frameTimer->stop();
    
    if (m_swsContext) {
        sws_freeContext(m_swsContext);
        m_swsContext = nullptr;
    }
    
    if (m_codecContext) {
        avcodec_free_context(&m_codecContext);
    }
    
    if (m_formatContext) {
        avformat_close_input(&m_formatContext);
    }
    
    m_videoWidget->clear();
    m_playPauseButton->setEnabled(false);
    m_playPauseButton->setVisible(false);
    m_statusLabel->setText("已关闭");
}

AVFrame *MainWindow::decodeFrame() {
    if (!m_formatContext || !m_codecContext) {
        return nullptr;
    }

    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();

    int ret;
    while ((ret = av_read_frame(m_formatContext, packet)) >= 0) {
        if (packet->stream_index == m_videoStreamIndex) {
            ret = avcodec_send_packet(m_codecContext, packet);
            if (ret < 0) {
                av_packet_free(&packet);
                av_frame_free(&frame);
                return nullptr;
            }

            ret = avcodec_receive_frame(m_codecContext, frame);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                //av_frame_free(&frame);
            } else if (ret < 0) {
                av_packet_free(&packet);
                av_frame_free(&frame);
                return nullptr;
            } else {
                av_packet_free(&packet);
                return frame;
            }
        }
        av_packet_unref(packet);
    }

    av_packet_free(&packet);
    av_frame_free(&frame);
    return nullptr;
}

QImage MainWindow::frameToImage(const AVFrame *frame) {
    if (!frame || !m_swsContext) {
        return QImage();
    }

    int width = frame->width;
    int height = frame->height;

    // 使用 std::unique_ptr 自动管理缓冲区内存，避免内存泄漏
    auto buffer = std::make_unique<uint8_t[]>(width * height * 4);
    uint8_t *rgbPointers[1] = {buffer.get()};
    int dstStride[1] = {(int)(width * 4)};

    // 转换帧格式：YUV -> RGB
    int ret = sws_scale(m_swsContext, frame->data, frame->linesize, 0, height,
                        rgbPointers, dstStride);
    if (ret < 0) {
        return QImage();
    }

    // 创建临时 QImage，使用 Format_ARGB32（Qt6 支持的 BGRA/RGBA 格式）
    // sws_scale 输出的是 FFmpeg AV_PIX_FMT_BGRA（每像素 4 字节：B-G-R-A）
    // Qt 的 Format_ARGB32 以 BGR 字节序存储，与 FFmpeg 的 xBGR/xBGRA 约定一致
    // 注意：虽然名为"ARGB"，但 Qt 内部实际使用 ABGR 字节序（A-B-G-R），
    // 但由于 Alpha 通道通常是全透明或不透明，所以 RGB 部分需要正确匹配
    QImage temp(buffer.get(), width, height, QImage::Format_RGB32, nullptr, nullptr);

    // 关键修复：使用 copy() 进行深拷贝，确保返回的 QImage 拥有自己的数据副本
    return temp.copy();
}

void MainWindow::onPlayPauseButtonClicked() {
    if (!m_isPlaying) {
        // 开始播放
        m_isPlaying = true;
        m_isPaused = false;
        m_playPauseButton->setText("暂停");
        m_frameStartTime = av_gettime_relative();
        m_frameCount = 0;
        m_frameTimer->start(33); // 约 30 FPS
        onFrameTimer();
    } else if (m_isPaused) {
        // 恢复播放
        m_isPaused = false;
        m_playPauseButton->setText("暂停");
        m_frameTimer->start(33);
    } else {
        // 暂停播放
        m_isPaused = true;
        m_playPauseButton->setText("继续");
        m_frameTimer->stop();
    }
}

void MainWindow::onFrameTimer() {
    if (!m_isPlaying || m_isPaused) {
        return;
    }
    
    AVFrame *frame = decodeFrame();
    if (frame) {
        QImage image = frameToImage(frame);
        if (!image.isNull()) {
            m_videoWidget->setImage(image);
        }
        av_frame_free(&frame);
        m_frameCount++;
        
        // 计算并显示帧率
        int64_t currentTime = av_gettime_relative();
        double elapsed = (currentTime - m_frameStartTime) / 1000000.0;
        if (elapsed > 0) {
            double fps = m_frameCount / elapsed;
            m_statusLabel->setText(QString("播放中 - FPS: %1").arg(fps, 0, 'f', 1));
        }
    } else {
        // 播放结束
        m_isPlaying = false;
        m_isPaused = false;
        m_frameTimer->stop();
        m_playPauseButton->setText("播放");
        m_statusLabel->setText("播放结束");
    }
}
