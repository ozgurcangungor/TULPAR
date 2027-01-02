# TULPAR ns-3 module (GPL-2.0-only).
#
# The agent modules are separate static targets, so the build itself enforces the
# dependency rules of RSD Table 4.25 and of MD1, MD5, MD9, MD14 and MD19: a module
# can include another module's headers only if it links that module's target.
# tools/check_static.py checks the include graph against tools/deps_rules.json.
#
# The ns-3 library "tulpar" holds the simulation harness (M-SIM): scenario
# controller, ground-truth store and event log. No agent target links it.

set(TULPAR_DIR ${CMAKE_CURRENT_SOURCE_DIR})

function(tulpar_static_target name)
  cmake_parse_arguments(T "" "" "SOURCES;INCLUDE;DEPS" ${ARGN})
  add_library(${name} STATIC ${T_SOURCES})
  set_target_properties(${name} PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_include_directories(${name} PUBLIC ${T_INCLUDE})
  target_link_libraries(${name} PUBLIC ${T_DEPS})
endfunction()

# Shared types and the write-only event sink.
tulpar_static_target(tulpar_common
  SOURCES ${TULPAR_DIR}/common/tulpar-event.cc
          ${TULPAR_DIR}/common/tulpar-agent-module.cc
  INCLUDE ${TULPAR_DIR}/common
  DEPS ${libcore}
)

# Vendored Botan 3.13.0 (RSD-CRY-01e). Only the M-CRY crypto core links it (tools/check_static.py,
# rule crypto); it is compiled optimized whatever the ns-3 build profile, so tests, runs and the
# benchmark use the same code.
get_filename_component(TULPAR_REPO_DIR "${TULPAR_DIR}" REALPATH)
get_filename_component(TULPAR_REPO_DIR "${TULPAR_REPO_DIR}" DIRECTORY)
set(TULPAR_BOTAN_DIR ${TULPAR_REPO_DIR}/third_party/botan-3.13.0)
tulpar_static_target(tulpar_botan
  SOURCES ${TULPAR_BOTAN_DIR}/botan_all.cpp
  INCLUDE ${TULPAR_BOTAN_DIR}
)
target_compile_options(tulpar_botan PRIVATE -O3 -g0 -w)

# M-CRY crypto core: no ns-3 dependency or registration, so the test library may link it too.
tulpar_static_target(tulpar_crypto
  SOURCES ${TULPAR_DIR}/agent/cry/tulpar-crypto-symmetric.cc
          ${TULPAR_DIR}/agent/cry/tulpar-crypto-random.cc
          ${TULPAR_DIR}/agent/cry/tulpar-crypto-pk.cc
  INCLUDE ${TULPAR_DIR}/agent/cry
)
target_link_libraries(tulpar_crypto PRIVATE tulpar_botan)

# M-CRY: every other module may use its services (Table 4.25, I6).
tulpar_static_target(tulpar_cry
  SOURCES ${TULPAR_DIR}/agent/cry/tulpar-cry.cc
  INCLUDE ${TULPAR_DIR}/agent/cry
  DEPS tulpar_common tulpar_crypto
)

# RSD-NET-01a: the mesh core builds without its ns-3 UDP adapter.
tulpar_static_target(tulpar_mesh_core
  SOURCES ${TULPAR_DIR}/agent/com/tulpar-mesh-core.cc
          ${TULPAR_DIR}/agent/com/tulpar-mesh-core.h
  INCLUDE ${TULPAR_DIR}/agent/com
)

tulpar_static_target(tulpar_hop_retry
  SOURCES ${TULPAR_DIR}/agent/com/tulpar-hop-retry.cc
  INCLUDE ${TULPAR_DIR}/agent/com
  DEPS ${libcore}
)

tulpar_static_target(tulpar_com
  SOURCES ${TULPAR_DIR}/agent/com/tulpar-com.cc
          ${TULPAR_DIR}/agent/com/tulpar-hello-header.cc
  INCLUDE ${TULPAR_DIR}/agent/com
  DEPS tulpar_common tulpar_cry tulpar_mesh_core ${libnetwork} ${libinternet} tulpar_hop_retry
)

foreach(m del evs obs sec mis)
  tulpar_static_target(tulpar_${m}
    SOURCES ${TULPAR_DIR}/agent/${m}/tulpar-${m}.cc
    INCLUDE ${TULPAR_DIR}/agent/${m}
    DEPS tulpar_common tulpar_cry
  )
endforeach()

# M-LSC links no agent module and no record decoder (MD19).
tulpar_static_target(tulpar_lsc
  SOURCES ${TULPAR_DIR}/agent/lsc/tulpar-lsc.cc
  INCLUDE ${TULPAR_DIR}/agent/lsc
  DEPS tulpar_common
)

# Agent root: wires the eight modules of one vehicle together.
tulpar_static_target(tulpar_agent
  SOURCES ${TULPAR_DIR}/agent/root/tulpar-agent.cc
          ${TULPAR_DIR}/agent/root/tulpar-digest.cc
  INCLUDE ${TULPAR_DIR}/agent/root
  DEPS tulpar_common tulpar_cry tulpar_com tulpar_del tulpar_evs tulpar_obs
       tulpar_sec tulpar_mis tulpar_lsc ${libnetwork}
)

# Versions for the result manifest (RSD-EXP-16b)
file(STRINGS ${PROJECT_SOURCE_DIR}/VERSION TULPAR_NS3_VERSION LIMIT_COUNT 1)
set_source_files_properties(sim/tulpar-result-manifest.cc PROPERTIES COMPILE_DEFINITIONS
  "TULPAR_NS3_VERSION=\"${TULPAR_NS3_VERSION}\";TULPAR_CMAKE_VERSION=\"${CMAKE_VERSION}\"")

build_lib(
  LIBNAME tulpar
  SOURCE_FILES sim/tulpar-exporter.cc
               sim/tulpar-json.cc
               sim/tulpar-json-schema.cc
               sim/tulpar-scenario-input.cc
               sim/tulpar-observation-input.cc
               sim/tulpar-platform-network.cc
               sim/tulpar-harness-input.cc
               sim/tulpar-result-manifest.cc
               sim/tulpar-run-identity.cc
               sim/tulpar-run-life-cycle.cc
               sim/tulpar-replay-log.cc
               sim/tulpar-scenario.cc
               sim/tulpar-streams.cc
               sim/tulpar-ground-truth.cc
               sim/tulpar-event-log.cc
  HEADER_FILES sim/tulpar-exporter.h
               sim/tulpar-json.h
               sim/tulpar-json-schema.h
               sim/tulpar-scenario-input.h
               sim/tulpar-observation-input.h
               sim/tulpar-platform-network.h
               sim/tulpar-harness-input.h
               sim/tulpar-result-manifest.h
               sim/tulpar-run-identity.h
               sim/tulpar-run-life-cycle.h
               sim/tulpar-replay-log.h
               sim/tulpar-scenario.h
               sim/tulpar-streams.h
  LIBRARIES_TO_LINK ${libcore}
                    ${libnetwork}
                    ${libinternet}
                    ${libmobility}
                    ${libolsr}
                    ${libwifi}
  TEST_SOURCES test/tulpar-g0-test-suite.cc
               test/tulpar-cry-test-suite.cc
               test/tulpar-del-test-suite.cc
               test/tulpar-sim-test-suite.cc
               test/tulpar-time-test-suite.cc
)

# The crypto and delivery suites call their respective modules directly. ns-3 links the test
# library with the plain signature of target_link_libraries, which later calls must also use.
if(TARGET tulpar-test)
  target_sources(tulpar-test PRIVATE ${TULPAR_DIR}/test/tulpar-com-test-suite.cc)
  target_sources(tulpar-test PRIVATE ${TULPAR_DIR}/test/tulpar-inputs-test-suite.cc)
  target_sources(tulpar-test PRIVATE ${TULPAR_DIR}/test/tulpar-manifest-test-suite.cc)
  target_sources(tulpar-test PRIVATE ${TULPAR_DIR}/test/tulpar-life-cycle-test-suite.cc)
  target_sources(tulpar-test PRIVATE ${TULPAR_DIR}/test/tulpar-replay-test-suite.cc)
  target_sources(tulpar-test PRIVATE ${TULPAR_DIR}/test/tulpar-viewer-test-suite.cc
                                     ${TULPAR_DIR}/examples/simdis-i01/replay-json.cc
                                     ${TULPAR_DIR}/examples/simdis-i01/replay-dataset.cc
                                     ${TULPAR_DIR}/examples/simdis-i01/replay-view.cc)
  target_compile_definitions(tulpar-test PRIVATE
    TULPAR_INPUT_DIR="${TULPAR_DIR}/sim/inputs"
    TULPAR_VECTOR_FILE="${TULPAR_DIR}/test/tulpar-run-identity-vectors.json")
  target_link_libraries(tulpar-test tulpar_mesh_core tulpar_hop_retry)
  target_link_libraries(tulpar-test tulpar_crypto)
  target_link_libraries(tulpar-test tulpar_del)
  target_sources(tulpar-test PRIVATE ${TULPAR_DIR}/test/tulpar-lsc-test-suite.cc)
  target_link_libraries(tulpar-test tulpar_lsc)
endif()

# Linked privately: the agent targets stay inside libtulpar and out of the ns-3
# export set. The test library links only the agent targets it exercises directly.
target_link_libraries(tulpar PRIVATE tulpar_agent)
