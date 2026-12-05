include(StringifyShaders)

set(EXECUTABLE ${PROJECT_NAME})

set(SOURCE_CODE
    globals.hpp
    main.cpp
    page_cache.cpp
    page_cache.hpp
    page_manager.cpp
    page_manager.hpp
    overlay.cpp
    overlay.hpp
    page_tables.cpp
    page_tables.hpp
    scene.cpp
    scene.hpp
)

add_executable(${EXECUTABLE} ${SOURCE_CODE})

target_include_directories(
    ${EXECUTABLE} PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${generated_shaders}
)

target_link_libraries(${PROJECT_NAME} PRIVATE vglx::vglx)

file(GLOB_RECURSE assets CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/*")
set(asset_stamp "${CMAKE_CURRENT_BINARY_DIR}/assets-$<CONFIG>.stamp")
add_custom_command(OUTPUT "${asset_stamp}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:${EXECUTABLE}>/assets"
    COMMAND ${CMAKE_COMMAND} -E touch "${asset_stamp}"
    DEPENDS ${assets}
    VERBATIM)
add_custom_target(mountain_assets DEPENDS "${asset_stamp}")
add_dependencies(${EXECUTABLE} mountain_assets)
