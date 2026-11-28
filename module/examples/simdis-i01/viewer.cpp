#include "tulpar-i02-request.h"

#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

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

    const bool ns3Run = argc == 3 && std::string(argv[1]) == "--ns3-run";
    if (argc != 2 && !ns3Run)
    {
        std::cerr << "Usage: tulpar_viewer_prototype [--ns3-run] POSITION_FILE\n"
                     "       tulpar_viewer_prototype --request-pause REQUEST_FILE REQUEST_ID\n";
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
