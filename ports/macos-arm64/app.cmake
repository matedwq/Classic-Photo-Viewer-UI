set(mac "${CMAKE_CURRENT_LIST_DIR}")
set(app "${CMAKE_CURRENT_BINARY_DIR}/ClassicPhotoViewer.app/Contents")
set(ext "${app}/PlugIns/ClassicPhotoThumbnail.appex/Contents")
file(STRINGS "src/format_registry.hpp" formats REGEX "^ *\\{L\"[.][a-zA-Z0-9]+\",")
foreach(line IN LISTS formats)
  string(REGEX MATCH "L\"[.]([a-zA-Z0-9]+)\"" token "${line}")
  string(APPEND CPV_EXTENSIONS "<string>${CMAKE_MATCH_1}</string>")
endforeach()
list(LENGTH formats n)
if(NOT n EQUAL 259)
  message(FATAL_ERROR "Bundle extensions differ from the file registry: ${n}")
endif()
# Only this host-side icon generator runs during cross compilation.
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Viewer.icns"
  COMMAND xcrun clang++ -DCPV_ICON_HOST -std=c++23 -fexperimental-library -O2 -ffp-contract=off -I src "${mac}/icon.cpp"
    src/app_icon.cpp src/ui_vector.cpp src/png.cpp src/deflate.cpp -o "${CMAKE_CURRENT_BINARY_DIR}/icon-tool"
  COMMAND "${CMAKE_CURRENT_BINARY_DIR}/icon-tool" "${CMAKE_CURRENT_BINARY_DIR}/Viewer.icns"
  DEPENDS "${mac}/icon.cpp" src/app_icon.cpp src/app_icon_mesh.hpp src/icon_encode.hpp src/ui_vector.cpp
    src/png.cpp src/png_detail.inc src/photo_detail.hpp src/deflate.cpp
  WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" VERBATIM)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/Viewer.icns" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
configure_file("${mac}/Thumbnail.plist.in" "${ext}/Info.plist" @ONLY)
add_executable(ClassicPhotoThumbnail "${mac}/thumbnail.cpp")
target_compile_options(ClassicPhotoThumbnail PRIVATE -fblocks -fapplication-extension)
set_property(SOURCE "${mac}/main.cpp" APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>")
target_link_options(ClassicPhotoThumbnail PRIVATE -Wl,-application_extension)
target_link_libraries(ClassicPhotoThumbnail PRIVATE cpv_thumbnail_core "-framework Foundation" "-framework QuickLookThumbnailing" "-framework CoreGraphics" objc)
set_target_properties(ClassicPhotoThumbnail PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ext}/MacOS")
add_executable(ClassicPhotoViewer MACOSX_BUNDLE "${mac}/main.cpp" "${CMAKE_CURRENT_BINARY_DIR}/Viewer.icns")
set_target_properties(ClassicPhotoViewer PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${mac}/Info.plist.in")
target_link_libraries(ClassicPhotoViewer PRIVATE cpv_benchmark cpv_diagnostic "-framework CoreFoundation" "-framework AppKit" "-framework Foundation" "-framework CoreGraphics" "-framework QuartzCore" objc)
add_dependencies(ClassicPhotoViewer ClassicPhotoThumbnail)
# Drop unreachable codecs and UI helpers from each final Mach-O independently.
foreach(product IN ITEMS ClassicPhotoViewer ClassicPhotoThumbnail)
  target_link_options(${product} PRIVATE "$<$<CONFIG:Release>:-Wl,-dead_strip>")
endforeach()
