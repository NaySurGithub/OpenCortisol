include(ExternalProject)

set(replay_jpeg_dir "${CMAKE_CURRENT_BINARY_DIR}/replay-jpeg")
set(replay_jpeg_name "${CMAKE_STATIC_LIBRARY_PREFIX}turbojpeg${CMAKE_STATIC_LIBRARY_SUFFIX}")
if(MSVC)
    set(replay_jpeg_name "turbojpeg-static.lib")
endif()
set(replay_jpeg_archive "${replay_jpeg_dir}/lib/${replay_jpeg_name}")
set(replay_jpeg_config)
if(CMAKE_CONFIGURATION_TYPES)
    set(replay_jpeg_archive "${replay_jpeg_dir}/lib/$<CONFIG>/${replay_jpeg_name}")
    set(replay_jpeg_config --config $<CONFIG>)
endif()

set(replay_jpeg_toolchain)
if(CMAKE_TOOLCHAIN_FILE)
    list(APPEND replay_jpeg_toolchain "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
endif()
ExternalProject_Add(CortisolReplayJpeg
    URL https://codeload.github.com/libjpeg-turbo/libjpeg-turbo/tar.gz/refs/tags/3.1.3
    URL_HASH SHA256=3a13a5ba767dc8264bc40b185e41368a80d5d5f945944d1dbaa4b2fb0099f4e5
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_DIR "${replay_jpeg_dir}/source"
    BINARY_DIR "${replay_jpeg_dir}/build"
    CMAKE_ARGS
        ${replay_jpeg_toolchain}
        "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}"
        "-DCMAKE_INSTALL_PREFIX=${replay_jpeg_dir}/install"
        "-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY=${replay_jpeg_dir}/lib"
        -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_CRT_DLL=ON -DWITH_TOOLS=OFF -DWITH_TESTS=OFF
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> ${replay_jpeg_config} --target turbojpeg-static
    BUILD_BYPRODUCTS "${replay_jpeg_archive}"
    INSTALL_COMMAND ""
)
add_library(cortisol_replay_jpeg STATIC IMPORTED)
set_target_properties(cortisol_replay_jpeg PROPERTIES IMPORTED_LOCATION "${replay_jpeg_archive}")
foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
    string(TOUPPER "${config}" config_upper)
    set_property(TARGET cortisol_replay_jpeg PROPERTY "IMPORTED_LOCATION_${config_upper}"
        "${replay_jpeg_dir}/lib/${config}/${replay_jpeg_name}")
endforeach()
add_dependencies(Cortisol CortisolReplayJpeg)
target_include_directories(Cortisol PRIVATE "${replay_jpeg_dir}/source/src")
target_compile_definitions(Cortisol PRIVATE CORTISOL_REPLAY_TURBO_JPEG)
target_link_libraries(Cortisol PRIVATE cortisol_replay_jpeg)
