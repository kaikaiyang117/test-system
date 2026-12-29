cmake_minimum_required(VERSION 3.16)
project(ThesisTestPlatform VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(Threads REQUIRED)

# ---- Bundled SQLite3 C Amalgamation ----
add_library(sqlite3_bundled STATIC
    third_party/sqlite3/sqlite3.c
)
target_include_directories(sqlite3_bundled PUBLIC third_party/sqlite3)
target_compile_definitions(sqlite3_bundled PRIVATE
    SQLITE_THREADSAFE=1
    SQLITE_ENABLE_JSON1
    SQLITE_OMIT_LOAD_EXTENSION
)

# ---- ANTLR4 C++ Runtime & Generated DRMSCLI Grammar ----
find_path(ANTLR4_INCLUDE_DIR antlr4-runtime/antlr4-runtime.h
    PATHS /usr/include /usr/local/include)
find_library(ANTLR4_LIBRARY antlr4-runtime
    PATHS /usr/lib /usr/local/lib /usr/lib/x86_64-linux-gnu)

if(ANTLR4_INCLUDE_DIR AND ANTLR4_LIBRARY)
    message(STATUS "Found ANTLR4 C++ Runtime: ${ANTLR4_LIBRARY}")
    add_library(drmscli_antlr STATIC
        grammar/generated/DRMSCLILexer.cpp
        grammar/generated/DRMSCLIParser.cpp
        grammar/generated/DRMSCLIVisitor.cpp
        grammar/generated/DRMSCLIBaseVisitor.cpp
    )
    target_include_directories(drmscli_antlr PUBLIC
        grammar/generated
        ${ANTLR4_INCLUDE_DIR}
        ${ANTLR4_INCLUDE_DIR}/antlr4-runtime
    )
    target_link_libraries(drmscli_antlr PUBLIC ${ANTLR4_LIBRARY})

    add_library(testflow_dsl_antlr STATIC
        grammar/generated_dsl/TestFlowDSLLexer.cpp
        grammar/generated_dsl/TestFlowDSLParser.cpp
        grammar/generated_dsl/TestFlowDSLVisitor.cpp
        grammar/generated_dsl/TestFlowDSLBaseVisitor.cpp
    )
    target_include_directories(testflow_dsl_antlr PUBLIC
        grammar/generated_dsl
        ${ANTLR4_INCLUDE_DIR}
        ${ANTLR4_INCLUDE_DIR}/antlr4-runtime
    )
    target_link_libraries(testflow_dsl_antlr PUBLIC ${ANTLR4_LIBRARY})
else()
    message(WARNING "ANTLR4 C++ runtime not found; building with NO_ANTLR4")
    add_compile_definitions(NO_ANTLR4)
endif()

# ---- Common Core Library ----
add_library(thesis_common STATIC
    src/common/path_lock_manager.cpp
    src/common/resource_tree.cpp
    src/common/resource_descriptor_loader.cpp
    src/protocol/mgmt_protocol.cpp
)
target_include_directories(thesis_common PUBLIC
    include
    third_party
    third_party/httplib
)
target_link_libraries(thesis_common PUBLIC Threads::Threads)

# ---- Center Control Node (test_center) ----
add_executable(test_center
    src/main_center.cpp
    src/center/ws_push_server.cpp
    src/center/global_resource_tree.cpp
    src/center/profile_manager.cpp
    src/center/center_tcp_server.cpp
    src/center/sqlite_store.cpp
    src/center/metric_analyzer.cpp
    src/center/sample_aggregator.cpp
    src/center/step_controller.cpp
    src/center/task_dispatcher.cpp
    src/center/assertion_evaluator.cpp
    src/center/timeline_controller.cpp
    src/center/event_watcher.cpp
    src/center/dynamic_plan_coordinator.cpp
    src/center/layered_verdict_engine.cpp
    src/center/stage_scheduler.cpp
    src/center/http_api_server.cpp
    src/node/drivers/http_port_driver.cpp
    src/compiler/semantic_checker.cpp
    src/compiler/stn_planner.cpp
    src/compiler/script_compiler.cpp
)
target_link_libraries(test_center PRIVATE
    thesis_common
    sqlite3_bundled
    Threads::Threads
    dl
)
if(TARGET drmscli_antlr)
    target_link_libraries(test_center PRIVATE drmscli_antlr testflow_dsl_antlr)
endif()

# ---- Node Test Execution Service (test_node) ----
add_executable(test_node
    src/main_node.cpp
    src/node/fault_recovery_timer.cpp
    src/node/periodic_sampler.cpp
    src/node/table_window_subscriber.cpp
    src/node/scheduled_task_runner.cpp
    src/node/local_step_executor.cpp
    src/node/node_tcp_client.cpp
    src/node/drivers/process_host_driver.cpp
    src/node/drivers/http_port_driver.cpp
    src/node/drivers/fault_injection_driver.cpp
    src/node/drivers/packet_replay_driver.cpp
)
target_link_options(test_node PRIVATE "-rdynamic")
target_link_libraries(test_node PRIVATE
    thesis_common
    Threads::Threads
    dl
)

# ---- Dynamic Extension Libraries (.so) ----
add_library(crms_protocol_ext SHARED
    src/plugins/crms_protocol_ext.cpp
    src/node/drivers/http_port_driver.cpp
)
target_include_directories(crms_protocol_ext PRIVATE include third_party third_party/httplib)
target_link_libraries(crms_protocol_ext PRIVATE thesis_common Threads::Threads)

add_library(sim_replay_ext SHARED
    src/plugins/sim_replay_ext.cpp
)
target_include_directories(sim_replay_ext PRIVATE include third_party)
target_link_libraries(sim_replay_ext PRIVATE thesis_common Threads::Threads)

add_library(json_telemetry_ext SHARED
    src/plugins/json_telemetry_ext.cpp
)
target_include_directories(json_telemetry_ext PRIVATE include third_party third_party/httplib)
target_link_libraries(json_telemetry_ext PRIVATE thesis_common Threads::Threads)

add_library(generic_adapter_ext SHARED
    src/plugins/json_telemetry_ext.cpp
)
target_include_directories(generic_adapter_ext PRIVATE include third_party third_party/httplib)
target_link_libraries(generic_adapter_ext PRIVATE thesis_common Threads::Threads)
