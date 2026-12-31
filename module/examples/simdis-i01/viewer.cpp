/*
 * Copyright (c) 2026 TULPAR project team
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */
// Offline replay viewer (RSD-VIS-05): tulpar_viewer DATASET_DIRECTORY [TIME_MS OBSERVER]

#include "replay-dataset.h"
#include "replay-panels.h"
#include "replay-scene.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <osg/ref_ptr>
#include <simCore/Common/Version.h>
#include <simVis/View.h>
#include <simVis/Viewer.h>
#include <string>
#include <string_view>

namespace
{

/**
 * Show a dataset until the window is closed.
 * @param dataset the dataset
 * @param timeMs logical time at the start
 * @param observerId observer at the start
 */
void
Run(const tulpar_viewer::ReplayDataset& dataset, uint64_t timeMs, const std::string& observerId)
{
    simCore::checkVersionThrow();
    osg::ref_ptr<simVis::Viewer> viewer =
        new simVis::Viewer(simVis::Viewer::WINDOWED, 40, 40, 1440, 900);
    viewer->getViewer()->setThreadingModel(osgViewer::ViewerBase::SingleThreaded);
    tulpar_viewer::ReplayScene scene(*viewer, dataset);
    osg::ref_ptr<tulpar_viewer::ReplayPanels> panels =
        new tulpar_viewer::ReplayPanels(dataset, scene);
    panels->Select(timeMs, observerId);
    viewer->getMainView()->getEventHandlers().emplace_front(panels.get());

    auto last = std::chrono::steady_clock::now();
    while (!viewer->getViewer()->done())
    {
        const auto now = std::chrono::steady_clock::now();
        panels->Advance(std::chrono::duration<double, std::milli>(now - last).count());
        last = now;
        viewer->frame();
    }
}

} // namespace

int
main(int argc, char** argv)
{
    uint64_t timeMs = 0;
    const std::string_view time = argc == 4 ? argv[2] : "0";
    const auto parsed = std::from_chars(time.data(), time.data() + time.size(), timeMs);
    if ((argc != 2 && argc != 4) || parsed.ec != std::errc() ||
        parsed.ptr != time.data() + time.size())
    {
        std::cerr << "Usage: tulpar_viewer DATASET_DIRECTORY [TIME_MS OBSERVER]\n";
        return 2;
    }
    try
    {
        const auto dataset = tulpar_viewer::LoadDataset(argv[1]);
        std::cout << "loaded " << dataset.platforms.size() << " platforms and "
                  << dataset.events.size() << " events of run " << dataset.runId << std::endl;
        Run(dataset, timeMs, argc == 4 ? argv[3] : dataset.platforms.front().platformId);
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
