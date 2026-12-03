// Winsock before any header that may include windows.h.
#include <winsock2.h>
#include <ws2tcpip.h>

#include "tulpar-i02-request.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <osg/Geode>
#include <osg/PositionAttitudeTransform>
#include <osg/ShapeDrawable>
#include <osgText/Text>
#include <osgViewer/GraphicsWindow>
#include <simCore/Common/Version.h>
#include <simVis/View.h>
#include <simVis/Viewer.h>


using Positions = std::map<std::string, osg::Vec3d>;
using Snapshots = std::map<unsigned, Positions>;

Snapshots loadSnapshots(const char* path)
{
    std::ifstream input(path);
    if (!input)
        throw std::runtime_error("Cannot open position file");

    Snapshots snapshots;
    std::string line;
    for (unsigned number = 1; std::getline(input, line); ++number)
    {
        std::istringstream row(line);
        long long tick;
        std::string label;
        double x;
        double y;
        row.imbue(std::locale::classic());
        std::string extra;
        if (!(row >> tick >> label >> x >> y) || (row >> extra) ||
            tick < 0 || tick > std::numeric_limits<unsigned>::max() ||
            !std::isfinite(x) || !std::isfinite(y) || x < 25 || x > 650 || y < 25 || y > 500 ||
            !snapshots[tick].emplace(label, osg::Vec3d(x, y, 0.0)).second)
        {
            throw std::runtime_error("Invalid position row " + std::to_string(number));
        }
    }
    if (snapshots.size() < 2 || snapshots.begin()->second.size() != 2)
        throw std::runtime_error("Expected at least two snapshots of two nodes");

    const auto& expected = snapshots.begin()->second;
    for (const auto& entry : snapshots)
    {
        const auto& positions = entry.second;
        if (positions.size() != expected.size())
            throw std::runtime_error("Unexpected number of labels");
        for (const auto& initial : expected)
            if (!positions.contains(initial.first))
                throw std::runtime_error("Snapshot label differs from the initial snapshot");
    }
    return snapshots;
}

class FrameCounter : public osg::Camera::DrawCallback
{
public:
    void operator()(osg::RenderInfo&) const override { ++count; }
    mutable unsigned count = 0;
};

osgText::Text* makeLabel(const std::string& text, const osg::Vec3& position)
{
    auto* label = new osgText::Text;
    label->setText(text);
    label->setPosition(position);
    label->setCharacterSize(20.0f);
    label->setColor(osg::Vec4(1.f, 1.f, 1.f, 1.f));
    return label;
}

int runViewer(const Snapshots& snapshots, bool ns3Run)
{
    simCore::checkVersionThrow();
    osg::ref_ptr<simVis::Viewer> viewer =
        new simVis::Viewer(simVis::Viewer::WINDOWED, 100, 100, 800, 600);
    auto* composite = viewer->getViewer();
    composite->setThreadingModel(osgViewer::ViewerBase::SingleThreaded);
    auto* mainView = viewer->getMainView();
    mainView->setCameraManipulator(nullptr);
    auto* camera = mainView->getCamera();
    camera->setProjectionMatrixAsOrtho(0, 800, 0, 600, 1, 100);
    camera->setViewMatrixAsLookAt(osg::Vec3(0, 0, 50), osg::Vec3(0, 0, 0), osg::Vec3(0, 1, 0));
    camera->setComputeNearFarMode(osg::CullSettings::DO_NOT_COMPUTE_NEAR_FAR);
    camera->setClearColor(osg::Vec4(0.04f, 0.07f, 0.12f, 1.f));

    osg::ref_ptr<osg::Group> scene = new osg::Group;
    scene->getOrCreateStateSet()->setMode(GL_LIGHTING, osg::StateAttribute::OFF);
    osg::ref_ptr<osg::Geode> heading = new osg::Geode;
    heading->addDrawable(makeLabel(ns3Run ? "NS-3 I-01 POSITION PLAYBACK" : "SYNTHETIC FIXTURE - NO NS-3 RUN", osg::Vec3(24, 560, 0)));
    scene->addChild(heading.get());

    std::map<std::string, osg::ref_ptr<osg::PositionAttitudeTransform>> markers;
    std::map<std::string, osg::ref_ptr<osgText::Text>> labels;
    for (const auto& initial : snapshots.begin()->second)
    {
        auto* transform = new osg::PositionAttitudeTransform;
        transform->setName(initial.first);
        auto* geode = new osg::Geode;
        auto* marker = new osg::ShapeDrawable(new osg::Sphere(osg::Vec3(), 9.f));
        marker->setColor(osg::Vec4(0.1f, 0.75f, 0.85f, 1.f));
        geode->addDrawable(marker);
        auto* label = makeLabel(initial.first, osg::Vec3(18, 0, 0));
        geode->addDrawable(label);
        labels.emplace(initial.first, label);
        transform->addChild(geode);
        scene->addChild(transform);
        markers.emplace(initial.first, transform);
    }

    mainView->setSceneData(scene.get());
    auto* window = dynamic_cast<osgViewer::GraphicsWindow*>(camera->getGraphicsContext());
    if (window == nullptr)
        throw std::runtime_error("No native graphics window");
    window->setWindowName(ns3Run ? "Tulpar I-01 - ns-3 playback" :
                                 "Tulpar I-01 - synthetic position playback");

    osg::ref_ptr<FrameCounter> frames = new FrameCounter;
    camera->setFinalDrawCallback(frames.get());
    composite->realize();
    if (!window->isRealized())
        throw std::runtime_error("OpenGL window failed to initialize");

    std::cout.imbue(std::locale::classic());
    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10);
    std::set<std::string> moved;
    const auto& initial = snapshots.begin()->second;
    for (const auto& [tick, positions] : snapshots)
    {
        for (const auto& [label, position] : positions)
        {
            auto* marker = markers.at(label).get();
            marker->setPosition(position);
            if (marker->getPosition() != initial.at(label))
                moved.insert(label);
        }
        const unsigned previous = frames->count;
        for (unsigned frame = 0; frame < 18 && !composite->done(); ++frame)
        {
            viewer->frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
        if (frames->count == previous)
            throw std::runtime_error("Snapshot did not render");
        for (const auto& [label, position] : positions)
        {
            const auto& rendered = markers.at(label)->getPosition();
            std::cout << "tick=" << tick << " label=" << labels.at(label)->getText().createUTF8EncodedString()
                      << " x=" << rendered.x() << " y=" << rendered.y() << '\n';
        }
        std::cout << "snapshot=" << tick << " rendered_frames=" << frames->count - previous << '\n';
    }
    std::cout << "nodes=" << markers.size() << " moved=" << moved.size()
              << " snapshots=" << snapshots.size() << " rendered_frames=" << frames->count << '\n';
    return 0;
}

/// Visible area of the live view in bridge coordinates.
struct LiveView
{
    double xMin;  ///< Left edge
    double yMin;  ///< Bottom edge
    double xMax;  ///< Right edge
    double yMax;  ///< Top edge
    double scale; ///< Bridge units per window pixel
};

/**
 * Fit the 800 x 600 pixel live window to the box from low to high (TULPAR-491). The box is
 * centred inside pixel margins of 40 (left, bottom), 160 (right, for the labels) and 90 (top,
 * for the heading); one bridge unit is never drawn larger than one pixel.
 *
 * @param low lower corner of every position received
 * @param high upper corner of every position received
 * @return the visible area
 */
LiveView fitLiveView(const osg::Vec3d& low, const osg::Vec3d& high)
{
    const double width = high.x() - low.x();
    const double height = high.y() - low.y();
    const double scale = std::max({1.0, width / 600.0, height / 470.0});
    const double xMin = low.x() - 40.0 * scale - (600.0 * scale - width) / 2.0;
    const double yMin = low.y() - 40.0 * scale - (470.0 * scale - height) / 2.0;
    return {xMin, yMin, xMin + 800.0 * scale, yMin + 600.0 * scale, scale};
}

// I-04 (TULPAR-131, RSD-SIM-03f): live frames from the display bridge over TCP (scripts/i04_relay.py).
// A frame is the bridge's "tick label x y" rows of one tick; the viewer derives nothing from them.
// The view grows to hold every position received so far, and markers, labels and the heading keep
// their size on screen (TULPAR-491).
int runLive(const std::string& host, const std::string& port, unsigned maxFrames)
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        throw std::runtime_error("WSAStartup failed");
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* address = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &address) != 0)
        throw std::runtime_error("Cannot resolve " + host + ":" + port);
    SOCKET link = INVALID_SOCKET;
    for (int attempt = 0; attempt < 50 && link == INVALID_SOCKET; ++attempt)
    {
        link = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (link != INVALID_SOCKET && connect(link, address->ai_addr, int(address->ai_addrlen)) != 0)
        {
            closesocket(link);
            link = INVALID_SOCKET;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }
    freeaddrinfo(address);
    if (link == INVALID_SOCKET)
        throw std::runtime_error("Cannot connect to the display bridge relay " + host + ":" + port);

    simCore::checkVersionThrow();
    osg::ref_ptr<simVis::Viewer> viewer =
        new simVis::Viewer(simVis::Viewer::WINDOWED, 100, 100, 800, 600);
    auto* composite = viewer->getViewer();
    composite->setThreadingModel(osgViewer::ViewerBase::SingleThreaded);
    auto* mainView = viewer->getMainView();
    mainView->setCameraManipulator(nullptr);
    auto* camera = mainView->getCamera();
    camera->setProjectionMatrixAsOrtho(0, 800, 0, 600, 1, 100);
    camera->setViewMatrixAsLookAt(osg::Vec3(0, 0, 50), osg::Vec3(0, 0, 0), osg::Vec3(0, 1, 0));
    camera->setComputeNearFarMode(osg::CullSettings::DO_NOT_COMPUTE_NEAR_FAR);
    camera->setClearColor(osg::Vec4(0.04f, 0.07f, 0.12f, 1.f));
    osg::ref_ptr<osg::Group> scene = new osg::Group;
    scene->getOrCreateStateSet()->setMode(GL_LIGHTING, osg::StateAttribute::OFF);
    osg::ref_ptr<osg::PositionAttitudeTransform> heading = new osg::PositionAttitudeTransform;
    heading->setPosition(osg::Vec3d(24, 560, 0));
    auto* headingText = new osg::Geode;
    headingText->addDrawable(makeLabel("NS-3 I-04 LIVE BRIDGE", osg::Vec3()));
    heading->addChild(headingText);
    scene->addChild(heading.get());
    mainView->setSceneData(scene.get());
    auto* window = dynamic_cast<osgViewer::GraphicsWindow*>(camera->getGraphicsContext());
    if (window == nullptr)
        throw std::runtime_error("No native graphics window");
    window->setWindowName("Tulpar I-04 - live display bridge");
    osg::ref_ptr<FrameCounter> frames = new FrameCounter;
    camera->setFinalDrawCallback(frames.get());
    composite->realize();
    if (!window->isRealized())
        throw std::runtime_error("OpenGL window failed to initialize");

    std::cout.imbue(std::locale::classic());
    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10);
    std::cout << "live connected " << host << ':' << port << std::endl;
    std::map<std::string, osg::ref_ptr<osg::PositionAttitudeTransform>> markers;
    std::map<std::string, osg::ref_ptr<osgText::Text>> labels;
    std::string currentTick;
    std::vector<std::pair<std::string, osg::Vec3d>> current;
    std::optional<std::pair<osg::Vec3d, osg::Vec3d>> bounds;
    unsigned applied = 0;
    auto apply = [&] {
        for (const auto& [label, position] : current)
        {
            if (!bounds)
                bounds.emplace(position, position);
            auto& [low, high] = *bounds;
            low = osg::Vec3d(std::min(low.x(), position.x()), std::min(low.y(), position.y()), 0.0);
            high = osg::Vec3d(std::max(high.x(), position.x()), std::max(high.y(), position.y()), 0.0);
        }
        const LiveView view = fitLiveView(bounds->first, bounds->second);
        camera->setProjectionMatrixAsOrtho(view.xMin, view.xMax, view.yMin, view.yMax, 1, 100);
        const osg::Vec3d pixel(view.scale, view.scale, 1.0);
        heading->setPosition(osg::Vec3d(view.xMin + 24.0 * view.scale, view.yMax - 40.0 * view.scale, 0.0));
        heading->setScale(pixel);
        for (const auto& [label, position] : current)
        {
            if (!markers.count(label))
            {
                auto* transform = new osg::PositionAttitudeTransform;
                auto* geode = new osg::Geode;
                auto* marker = new osg::ShapeDrawable(new osg::Sphere(osg::Vec3(), 9.f));
                marker->setColor(osg::Vec4(0.1f, 0.75f, 0.85f, 1.f));
                geode->addDrawable(marker);
                auto* text = makeLabel(label, osg::Vec3(18, 0, 0));
                geode->addDrawable(text);
                transform->addChild(geode);
                scene->addChild(transform);
                markers.emplace(label, transform);
                labels.emplace(label, text);
            }
            markers.at(label)->setPosition(position);
        }
        for (auto& entry : markers)
            entry.second->setScale(pixel);
        const unsigned previous = frames->count;
        for (unsigned frame = 0; frame < 3 && !composite->done(); ++frame)
            viewer->frame();
        if (frames->count == previous)
            throw std::runtime_error("Live frame did not render");
        for (const auto& [label, position] : current)
        {
            const auto& rendered = markers.at(label)->getPosition();
            std::cout << "live tick=" << currentTick << " label="
                      << labels.at(label)->getText().createUTF8EncodedString() << " x=" << rendered.x()
                      << " y=" << rendered.y() << '\n';
        }
        std::cout << "live_view=" << currentTick << " x_min=" << view.xMin << " y_min=" << view.yMin
                  << " x_max=" << view.xMax << " y_max=" << view.yMax << '\n';
        std::cout << "live_frame=" << currentTick << " rendered_frames=" << frames->count - previous
                  << std::endl;
        ++applied;
        current.clear();
    };

    std::string buffer;
    bool closed = false;
    while (!closed && !(maxFrames > 0 && applied >= maxFrames) && !composite->done())
    {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(link, &readable);
        timeval wait{0, 16000};
        if (select(0, &readable, nullptr, nullptr, &wait) > 0)
        {
            char data[4096];
            const int received = recv(link, data, sizeof(data), 0);
            if (received <= 0)
                closed = true;
            else
                buffer.append(data, received);
        }
        for (auto end = buffer.find('\n'); end != std::string::npos; end = buffer.find('\n'))
        {
            std::istringstream row(buffer.substr(0, end));
            buffer.erase(0, end + 1);
            row.imbue(std::locale::classic());
            std::string tick, label;
            double x, y;
            if (!(row >> tick >> label >> x >> y))
                throw std::runtime_error("Invalid live row");
            if (!current.empty() && tick != currentTick)
            {
                apply();
                if (maxFrames > 0 && applied >= maxFrames)
                    break;
            }
            currentTick = tick;
            current.emplace_back(label, osg::Vec3d(x, y, 0.0));
        }
        viewer->frame();
    }
    if (closed && !current.empty())
        apply();
    closesocket(link);
    WSACleanup();
    std::cout << "live frames=" << applied << " end=" << (closed ? "closed" : "limit")
              << " rendered_frames=" << frames->count << std::endl;
    return 0;
}

int main(int argc, char** argv)
{
    if (argc == 4 && std::string_view(argv[1]) == "--request-pause")
    {
        try
        {
            tulpar::bridge::WritePauseRequest(argv[2], argv[3]);
            return 0;
        }
        catch (const std::runtime_error& error)
        {
            std::cerr << error.what() << '\n';
            return 1;
        }
    }

    if (argc == 5 && std::string_view(argv[1]) == "--live")
    {
        try
        {
            return runLive(argv[2], argv[3], static_cast<unsigned>(std::stoul(argv[4])));
        }
        catch (const std::exception& error)
        {
            std::cerr << error.what() << '\n';
            return 1;
        }
    }
    const bool ns3Run = argc == 3 && std::string(argv[1]) == "--ns3-run";
    if (argc != 2 && !ns3Run)
    {
        std::cerr << "Usage: tulpar_viewer_prototype [--ns3-run] POSITION_FILE\n"
                     "       tulpar_viewer_prototype --request-pause REQUEST_FILE REQUEST_ID\n"
                     "       tulpar_viewer_prototype --live HOST PORT MAX_FRAMES\n";
        return 2;
    }
    try
    {
        return runViewer(loadSnapshots(argv[ns3Run ? 2 : 1]), ns3Run);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
