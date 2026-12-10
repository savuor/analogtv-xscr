#include "precomp.hpp"

#include "qt_output.hpp"
#include "utils.hpp"

#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtGui/QImage>
#include <QtGui/QPainter>


namespace atv
{

class FrameWindow : public QWidget
{
public:
    void setFrame(const cv::Mat& m)
    {
        if (m.channels() == 3)
            cv::cvtColor(m, frame, cv::COLOR_BGR2BGRA);
        else
            m.copyTo(frame);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (frame.empty())
            return;

        const bool benchmark = Log::getVerbosity() >= 2;
        const auto start = benchmark ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        {
            QImage image(frame.data, frame.cols, frame.rows, static_cast<int>(frame.step), QImage::Format_RGB32);
            QPainter painter(this);
            painter.drawImage(this->rect(), image);
        }
        if (benchmark)
            paintTiming.add(std::chrono::steady_clock::now() - start);
    }

private:
    cv::Mat frame;
    Timing paintTiming{"paint"};
};


struct QtOutput::Impl
{
    explicit Impl(cv::Size imgSize);
    ~Impl();

    void send(const cv::Mat& m);

    FrameWindow* window = nullptr;
    Timing sendTiming{"send"};
};


QtOutput::Impl::Impl(cv::Size imgSize)
{
    if (!QApplication::instance())
    {
        static int dummyArgc = 1;
        static char dummyAppName[] = "analogtv";
        static char* dummyArgv[] = { dummyAppName, nullptr };
        static auto fallbackApp = std::make_unique<QApplication>(dummyArgc, dummyArgv);
    }

    window = new FrameWindow();
    window->setWindowTitle("AnalogTV Output");
    window->resize(imgSize.width, imgSize.height);
    window->setFixedSize(imgSize.width, imgSize.height);

    window->show();
}

void QtOutput::Impl::send(const cv::Mat& m)
{
    if (m.empty())
        return;
    if (m.type() != CV_8UC3 && m.type() != CV_8UC4)
        throw std::invalid_argument("Qt output requires an 8-bit BGR or BGRA image");

    const bool benchmark = Log::getVerbosity() >= 2;
    const auto start = benchmark ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};

    window->setFrame(m);

    if (benchmark)
        sendTiming.add(std::chrono::steady_clock::now() - start);
}

QtOutput::Impl::~Impl()
{
    if (window)
    {
        window->close();
        delete window;
        window = nullptr;
    }
}


QtOutput::QtOutput(cv::Size imgSize)
    : impl(std::make_unique<Impl>(imgSize))
{
}

void QtOutput::send(const cv::Mat& m)
{
    impl->send(m);
}

QtOutput::~QtOutput() = default;


namespace
{
struct QtOutputRegister
{
    QtOutputRegister()
    {
        Output::registerFactory("qt",
            [](const nlohmann::json&, cv::Size size) {
                return std::make_shared<QtOutput>(size);
            },
            [](const ParametricString&, cv::Size size) {
                return std::make_shared<QtOutput>(size);
            });
    }
} qtOutputRegister;
}

} // ::atv
