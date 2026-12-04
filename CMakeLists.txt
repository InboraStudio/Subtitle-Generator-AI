cmake_minimum_required(VERSION 3.25)
project(SubtitleGeneratorAI VERSION 2.2.2 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC OFF)

# GPU acceleration backend for whisper.cpp/ggml. Vulkan is the recommended
# choice on AMD and Intel: it needs no vendor SDK, and on RDNA/Arc hardware ggml
# picks up cooperative-matrix (tensor core) paths through it.
set(GPU_BACKEND "none" CACHE STRING
    "GPU backend for whisper.cpp: none, vulkan, cuda or hip")
set_property(CACHE GPU_BACKEND PROPERTY STRINGS none vulkan cuda hip)

# Superseded by GPU_BACKEND. Kept for backwards-compatibility.
option(WITH_CUDA "Deprecated: use -DGPU_BACKEND=cuda" OFF)

option(USE_BUNDLED_WHISPER "Use bundled whisper.cpp sources" ON)

string(TOLOWER "${GPU_BACKEND}" _gpu_backend)

if(WITH_CUDA)
    if(_gpu_backend STREQUAL "none")
        message(WARNING "WITH_CUDA is deprecated; prefer -DGPU_BACKEND=cuda")
        set(_gpu_backend "cuda")
    elseif(NOT _gpu_backend STREQUAL "cuda")
        message(FATAL_ERROR
            "WITH_CUDA=ON conflicts with GPU_BACKEND=${GPU_BACKEND}. "
            "Set only GPU_BACKEND.")
    endif()
endif()

# Turn everything off first to reset cached variables when switching backends
set(GGML_VULKAN OFF CACHE BOOL "" FORCE)
set(GGML_CUDA OFF CACHE BOOL "" FORCE)
set(GGML_HIP OFF CACHE BOOL "" FORCE)

# These have to be set before whisper.cpp is added, so ggml sees them.
if(_gpu_backend STREQUAL "vulkan")
    set(GGML_VULKAN ON CACHE BOOL "" FORCE)
elseif(_gpu_backend STREQUAL "cuda")
    set(GGML_CUDA ON CACHE BOOL "" FORCE)
elseif(_gpu_backend STREQUAL "hip")
    set(GGML_HIP ON CACHE BOOL "" FORCE)
elseif(NOT _gpu_backend STREQUAL "none")
    message(FATAL_ERROR
        "Unknown GPU_BACKEND '${GPU_BACKEND}' (expected none, vulkan, cuda or hip)")
endif()

if(_gpu_backend STREQUAL "none" AND APPLE)
    # ggml enables GGML_METAL by default on Apple platforms
    message(STATUS "GPU backend: Metal")
elseif(_gpu_backend STREQUAL "none")
    message(STATUS "GPU backend: none (CPU inference only)")
else()
    message(STATUS "GPU backend: ${_gpu_backend}")
endif()

# Shown in the app and stamped into the installer; CI overrides it from the tag.
set(APP_VERSION "${PROJECT_VERSION}" CACHE STRING "Version shown to users")

find_package(Qt6 REQUIRED COMPONENTS Widgets Core Concurrent Network)

set(SOURCES
    src/main.cpp
    src/core/AudioExtractor.cpp
    src/core/FfmpegLocator.cpp
    src/core/TranscriptionEngine.cpp
    src/core/TranslationEngine.cpp
    src/core/SubtitleWriter.cpp
    src/core/VideoEmbedder.cpp
    src/pipeline/JobQueue.cpp
    src/pipeline/BatchProcessor.cpp
    src/pipeline/ProcessingWorker.cpp
    src/pipeline/FileScanner.cpp
    src/monitor/SystemMonitor.cpp
    src/monitor/MonitorWorker.cpp
    src/logging/Logger.cpp
    src/logging/LogModel.cpp
    src/ui/MainWindow.cpp
    src/ui/SidebarWidget.cpp
    src/ui/Theme.cpp
    src/ui/panels/AboutPanel.cpp
    src/ui/panels/InputPanel.cpp
    src/ui/panels/SettingsPanel.cpp
    src/ui/panels/ProgressPanel.cpp
    src/ui/widgets/CircularProgressWidget.cpp
    src/ui/widgets/SystemStatsWidget.cpp
    src/ui/widgets/LogPanel.cpp
    src/ui/widgets/JobListWidget.cpp
    src/ui/widgets/ToggleSwitch.cpp
    src/ui/widgets/ModelDownloadDialog.cpp
    src/ui/widgets/SubtitlePreview.cpp
)

set(HEADERS
    src/core/AudioExtractor.h
    src/core/FfmpegLocator.h
    src/core/TranscriptionEngine.h
    src/core/TranslationEngine.h
    src/core/SubtitleWriter.h
    src/core/VideoEmbedder.h
    src/pipeline/Job.h
    src/pipeline/JobQueue.h
    src/pipeline/BatchProcessor.h
    src/pipeline/ProcessingWorker.h
    src/pipeline/FileScanner.h
    src/monitor/SystemMonitor.h
    src/monitor/MonitorWorker.h
    src/logging/Logger.h
    src/logging/LogModel.h
    src/ui/MainWindow.h
    src/ui/SidebarWidget.h
    src/ui/Theme.h
    src/ui/panels/AboutPanel.h
    src/ui/panels/InputPanel.h
    src/ui/panels/SettingsPanel.h
    src/ui/panels/ProgressPanel.h
    src/ui/widgets/CircularProgressWidget.h
    src/ui/widgets/SystemStatsWidget.h
    src/ui/widgets/LogPanel.h
    src/ui/widgets/JobListWidget.h
    src/ui/widgets/ToggleSwitch.h
    src/ui/widgets/ModelDownloadDialog.h
    src/ui/widgets/SubtitlePreview.h
)

# third_party/whisper.cpp is a gitlink without a .gitmodules entry, so a plain
# `git clone` (or the GitHub "Source code" zip) leaves it empty. Fetch the
# pinned commit at configure time so `cmake -S . -B build` just works.
# Must match the gitlink (git ls-tree HEAD third_party/) and the Makefile.
set(WHISPER_PINNED_COMMIT "642b5d3260e020c2fc6f34a9569d10ddd7672963")
set(_whisper_dir "${CMAKE_SOURCE_DIR}/third_party/whisper.cpp")
if(USE_BUNDLED_WHISPER AND NOT EXISTS "${_whisper_dir}/CMakeLists.txt")
    set(_whisper_commit "${WHISPER_PINNED_COMMIT}")
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" ls-tree HEAD third_party/whisper.cpp
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            OUTPUT_VARIABLE _whisper_ls
            ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
        # "160000 commit <sha>\tthird_party/whisper.cpp"
        if(_whisper_ls MATCHES "commit ([0-9a-f]+)")
            string(LENGTH "${CMAKE_MATCH_1}" _sha_len)
            if(_sha_len EQUAL 40)
                set(_whisper_commit "${CMAKE_MATCH_1}")
            endif()
        endif()
    endif()

    set(_whisper_url
        "https://github.com/ggml-org/whisper.cpp/archive/${_whisper_commit}.tar.gz")
    set(_whisper_tar "${CMAKE_BINARY_DIR}/_deps/whisper-${_whisper_commit}.tar.gz")
    message(STATUS "third_party/whisper.cpp is empty - fetching ${_whisper_commit}")
    file(DOWNLOAD "${_whisper_url}" "${_whisper_tar}"
         STATUS _whisper_dl TLS_VERIFY ON)
    list(GET _whisper_dl 0 _whisper_dl_code)
    if(NOT _whisper_dl_code EQUAL 0)
        list(GET _whisper_dl 1 _whisper_dl_msg)
        message(FATAL_ERROR
            "Could not download whisper.cpp (${_whisper_dl_msg}).\n"
            "Download ${_whisper_url} manually and extract it into "
            "third_party/whisper.cpp, then configure again.")
    endif()
    set(_whisper_tmp "${CMAKE_BINARY_DIR}/_deps/whisper-src")
    file(REMOVE_RECURSE "${_whisper_tmp}")
    file(ARCHIVE_EXTRACT INPUT "${_whisper_tar}" DESTINATION "${_whisper_tmp}")
    file(GLOB _whisper_extracted LIST_DIRECTORIES true "${_whisper_tmp}/whisper.cpp-*")
    file(COPY "${_whisper_extracted}/" DESTINATION "${_whisper_dir}")
    file(REMOVE_RECURSE "${_whisper_tmp}")
endif()

# Portable CPU code: ggml is built as shared libraries with one CPU backend
# per x86 generation (SSE4.2, AVX, AVX2, AVX-512...). The app loads the best
# one the user's processor supports at runtime (TranscriptionEngine), so it
# neither crashes with "illegal instruction" on older CPUs nor gives up AVX2
# speed on newer ones. The GPU backend becomes a separate library too, which
# the app loads only when GPU inference is enabled. Apple builds stay static
# (one CPU per architecture, Metal built in).
if(NOT APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|x64)$")
    set(_dynamic_backends_default ON)
else()
    set(_dynamic_backends_default OFF)
endif()
option(GGML_DYNAMIC_BACKENDS
    "Build ggml backends as runtime-loaded libraries with all x86 CPU variants"
    ${_dynamic_backends_default})
if(GGML_DYNAMIC_BACKENDS AND USE_BUNDLED_WHISPER)
    set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
    set(GGML_BACKEND_DL ON CACHE BOOL "" FORCE)
    set(GGML_CPU_ALL_VARIANTS ON CACHE BOOL "" FORCE)
    set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
    message(STATUS "ggml: dynamic backends, all x86 CPU variants")
endif()

# whisper/ggml libraries and the backend modules must sit next to the exe:
# that is where Windows finds DLLs and where the app looks for backends.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

if(USE_BUNDLED_WHISPER)
    set(WHISPER_BUILD_TESTS OFF CACHE BOOL "Disable whisper tests" FORCE)
    set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "Disable whisper examples" FORCE)
    set(WHISPER_BUILD_SERVER OFF CACHE BOOL "Disable whisper server" FORCE)
    
    add_subdirectory(${CMAKE_SOURCE_DIR}/third_party/whisper.cpp)
    set(WHISPER_AVAILABLE TRUE)
else()
    find_library(WHISPER_LIB whisper)
    if(WHISPER_LIB)
        set(WHISPER_AVAILABLE TRUE)
    else()
        set(WHISPER_AVAILABLE FALSE)
        message(WARNING "whisper.cpp not found - transcription will be disabled")
    endif()
endif()

qt_add_resources(RESOURCES resources/app.qrc)

if(WIN32)
    # Stamp APP_VERSION into the .exe's version info (Explorer > Properties).
    # "2.1.2-dev.abc1234" -> 2,1,2,0
    string(REGEX MATCHALL "[0-9]+" _ver_parts "${APP_VERSION}")
    list(LENGTH _ver_parts _ver_len)
    while(_ver_len LESS 4)
        list(APPEND _ver_parts 0)
        list(LENGTH _ver_parts _ver_len)
    endwhile()
    list(SUBLIST _ver_parts 0 4 _ver_parts)
    list(JOIN _ver_parts "," RC_VERSION_COMMA)
    list(JOIN _ver_parts "." RC_VERSION_DOT)
    set(APP_ICO_PATH "${CMAKE_SOURCE_DIR}/resources/icons/app.ico")
    configure_file(resources/app.rc.in "${CMAKE_BINARY_DIR}/app.rc" @ONLY)
    set(APP_SOURCES ${SOURCES} ${HEADERS} ${RESOURCES} "${CMAKE_BINARY_DIR}/app.rc")
    add_executable(SubtitleGeneratorAI WIN32 ${APP_SOURCES})
elseif(APPLE)
    # Dock / Finder icon for the .app bundle
    set(APP_ICNS "${CMAKE_SOURCE_DIR}/resources/icons/app.icns")
    set_source_files_properties(${APP_ICNS} PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources")
    add_executable(SubtitleGeneratorAI ${SOURCES} ${HEADERS} ${RESOURCES} ${APP_ICNS})
    set_target_properties(SubtitleGeneratorAI PROPERTIES
        MACOSX_BUNDLE_ICON_FILE "app.icns"
        MACOSX_BUNDLE_BUNDLE_NAME "Subtitle Generator AI"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.inborastudio.subtitlegeneratorai"
        MACOSX_BUNDLE_BUNDLE_VERSION "${APP_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${APP_VERSION}")
else()
    add_executable(SubtitleGeneratorAI ${SOURCES} ${HEADERS} ${RESOURCES})
endif()

target_include_directories(SubtitleGeneratorAI PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party/whisper.cpp/include
    ${CMAKE_SOURCE_DIR}/third_party/whisper.cpp/ggml/include
)

target_link_libraries(SubtitleGeneratorAI PRIVATE
    Qt6::Widgets
    Qt6::Core
    Qt6::Concurrent
    Qt6::Network
)

target_compile_definitions(SubtitleGeneratorAI PRIVATE
    APP_VERSION="${APP_VERSION}")

# Let app code know which GPU backend was selected at build time.
if(_gpu_backend STREQUAL "cuda")
    target_compile_definitions(SubtitleGeneratorAI PRIVATE GPU_BACKEND_CUDA)
elseif(_gpu_backend STREQUAL "vulkan")
    target_compile_definitions(SubtitleGeneratorAI PRIVATE GPU_BACKEND_VULKAN)
elseif(_gpu_backend STREQUAL "hip")
    target_compile_definitions(SubtitleGeneratorAI PRIVATE GPU_BACKEND_HIP)
endif()

if(WHISPER_AVAILABLE)
    if(USE_BUNDLED_WHISPER)
        target_link_libraries(SubtitleGeneratorAI PRIVATE whisper)
    else()
        target_link_libraries(SubtitleGeneratorAI PRIVATE ${WHISPER_LIB})
    endif()
    target_compile_definitions(SubtitleGeneratorAI PRIVATE WHISPER_AVAILABLE)
    if(GGML_DYNAMIC_BACKENDS AND USE_BUNDLED_WHISPER)
        target_compile_definitions(SubtitleGeneratorAI PRIVATE GGML_DYNAMIC_BACKENDS)
    endif()
endif()

if(WIN32)
    target_link_libraries(SubtitleGeneratorAI PRIVATE
        pdh
        psapi
        winmm
        dxgi
    )
endif()

if(APPLE)
    # GPU utilisation via the IOAccelerator PerformanceStatistics dictionary
    target_link_libraries(SubtitleGeneratorAI PRIVATE
        "-framework IOKit"
        "-framework CoreFoundation"
    )
endif()

if(MSVC)
    target_compile_options(SubtitleGeneratorAI PRIVATE /W3 /O2)
else()
    target_compile_options(SubtitleGeneratorAI PRIVATE -Wall -O2)
endif()

set_target_properties(SubtitleGeneratorAI PROPERTIES
    OUTPUT_NAME "SubtitleGeneratorAI"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# BUNDLE is required when the target is a macOS .app (CMAKE_MACOSX_BUNDLE=ON).
install(TARGETS SubtitleGeneratorAI
    RUNTIME DESTINATION .
    BUNDLE DESTINATION .)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/bin/" DESTINATION bin)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/models/" DESTINATION models)
