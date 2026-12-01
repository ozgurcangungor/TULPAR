/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * SIMDIS integration gate I-00 (TULPAR-127): open an empty 3D scene with SIMDIS SDK 1.25.
 * Exit 0 when the native window realizes, the scene holds no drawable and at least 12 frames
 * are rendered. Built and run on Windows by scripts/i00_windows.ps1. Display only; not
 * verification evidence.
 */
#include <chrono>
#include <iostream>
#include <thread>

#include <osg/Group>
#include <osg/NodeVisitor>
#include <osgViewer/GraphicsWindow>
#include <simCore/Common/Version.h>
#include <simVis/View.h>
#include <simVis/Viewer.h>

class RenderedFrames : public osg::Camera::DrawCallback
{
public:
    void operator()(osg::RenderInfo&) const override
    {
        ++count;
    }

    mutable unsigned count = 0;
};

class SceneDrawables : public osg::NodeVisitor
{
public:
    SceneDrawables() : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN) {}

    void apply(osg::Node& node) override
    {
        if (node.asDrawable() != nullptr)
            ++count;
        traverse(node);
    }

    unsigned count = 0;
};

int main()
{
    simCore::checkVersionThrow();

    osg::ref_ptr<simVis::Viewer> viewer = new simVis::Viewer(
        simVis::Viewer::WINDOWED, 100, 100, 800, 600);
    auto* composite = viewer->getViewer();
    composite->setThreadingModel(osgViewer::ViewerBase::SingleThreaded);

    auto* mainView = viewer->getMainView();
    osg::ref_ptr<osg::Group> emptyScene = new osg::Group;
    mainView->setSceneData(emptyScene.get());

    auto* camera = mainView->getCamera();
    auto* window = dynamic_cast<osgViewer::GraphicsWindow*>(camera->getGraphicsContext());
    if (window == nullptr)
    {
        std::cerr << "No native graphics window\n";
        return 1;
    }
    window->setWindowName("SIMDIS I-00 - Empty 3D scene");

    osg::ref_ptr<RenderedFrames> frames = new RenderedFrames;
    camera->setFinalDrawCallback(frames.get());
    composite->realize();
    if (!window->isRealized())
    {
        std::cerr << "Native graphics window could not initialize its OpenGL context\n";
        return 2;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    while (!composite->done() && std::chrono::steady_clock::now() < deadline)
    {
        viewer->frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    SceneDrawables drawables;
    emptyScene->accept(drawables);
    std::cout << "realized=" << window->isRealized()
              << " scene_drawables=" << drawables.count
              << " rendered_frames=" << frames->count << '\n';
    return frames->count >= 12 && drawables.count == 0 ? 0 : 3;
}
