cmake_minimum_required(VERSION 3.29)
project(CustomLootFilter VERSION 1.0.0 LANGUAGES CXX RC)
option(CLF_ENABLE_TEST_ITEM "Build the retained developer Test Item tool" OFF)

set(D2RL_SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../PluginSDK/SDK-0.4.0"
    CACHE PATH "D2RLoader PluginSDK 0.4.0")
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Custom Loot Filter requires the Windows x64 MSVC toolchain.")
endif()

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/config/custom-loot-filter.toml" DEFAULT_TOML)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/custom-loot-filter.toml)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/examples/premade-filters/01 Balanced Highlights.toml" DEFAULT_FILTER)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "examples/premade-filters/01 Balanced Highlights.toml")
configure_file(src/default_config.hpp.in generated/default_config.hpp @ONLY)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/LootFilterEditorhd.json" EDITOR_LAYOUT)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/editor-strings.json" EDITOR_STRINGS)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/index-art-defaults.json" EDITOR_INDEX_ART)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/item-tint-defaults.json" EDITOR_TINT_DEFAULTS)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS resources/item-tint-defaults.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS resources/index-art-defaults.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS resources/LootFilterEditorhd.json resources/editor-strings.json)
configure_file(src/editor_resources.hpp.in generated/editor_resources.hpp @ONLY)
set(EDITOR_ASSET_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources")
configure_file(src/editor_sprites.rc.in generated/editor_sprite_resources.rc @ONLY)
set(SOUND_ASSET_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources/source/sounds")
configure_file(src/drop_sounds.rc.in generated/drop_sound_resources.rc @ONLY)
file(GLOB SOUND_ASSETS CONFIGURE_DEPENDS "${SOUND_ASSET_DIRECTORY}/*.wav")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SOUND_ASSETS})
file(GLOB EDITOR_SPRITES CONFIGURE_DEPENDS "${EDITOR_ASSET_DIRECTORY}/editor-*.sprite")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${EDITOR_SPRITES})

add_library(custom_loot_filter SHARED src/plugin.cpp src/plugin.rc)
set_source_files_properties(src/plugin.rc PROPERTIES OBJECT_DEPENDS "${EDITOR_SPRITES};${SOUND_ASSETS}")
target_include_directories(custom_loot_filter PRIVATE
    "${D2RL_SDK_ROOT}/include" "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(custom_loot_filter PRIVATE winmm)

target_compile_features(custom_loot_filter PRIVATE cxx_std_20)
target_compile_definitions(custom_loot_filter PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX
    CLF_ENABLE_TEST_ITEM=$<BOOL:${CLF_ENABLE_TEST_ITEM}>)
target_compile_options(custom_loot_filter PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /EHsc /utf-8>)
target_link_options(custom_loot_filter PRIVATE /INCREMENTAL:NO /Brepro)
set_target_properties(custom_loot_filter PROPERTIES OUTPUT_NAME d2rl-custom-loot-filter PREFIX "")

install(TARGETS custom_loot_filter RUNTIME DESTINATION d2rloader/plugins CONFIGURATIONS Release)
# Defaults remain embedded/build templates. The plugin creates its own runtime
# configuration on first use; archives contain only clearly labeled examples.
# Public profiles are an explicit allowlist. Local/test filters must never be
# picked up through directory-wide installs or source archives.
set(CLF_PUBLIC_FILTERS
    "01 Balanced Highlights.toml" "02 Leveling Companion.toml"
    "03 Runeword Workshop.toml" "04 Grail Collector.toml" "05 Quiet Endgame.toml")
foreach(profile IN LISTS CLF_PUBLIC_FILTERS)
  install(FILES "examples/premade-filters/${profile}"
      DESTINATION "d2rloader/config/Loot Filters" CONFIGURATIONS Release)
endforeach()
install(FILES examples/premade-filters/FILTERS.md
    DESTINATION "d2rloader/config/Loot Filters" CONFIGURATIONS Release)

# Build the independent converter with its own Python build.py before packaging.
# Ordinary DLL builds do not need Python or the converter.
set(CLF_CONVERTER_PACKAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/converter/portable"
    CACHE PATH "Verified portable Loot Filter Converter package")
foreach(asset LootFilterConverter.exe README.md LICENSE THIRD_PARTY_NOTICES.md
        LICENSE-Python.txt LICENSE-PyInstaller.txt SHA256.txt)
  install(FILES "${CLF_CONVERTER_PACKAGE_DIR}/${asset}"
      DESTINATION d2rloader/plugins/custom-loot-filter/tools/loot-filter-converter
      CONFIGURATIONS Release)
endforeach()
install(FILES README.md FILTER_SETUP.md SKILL_EFFECTS.md SCREENSHOTS.md CHANGELOG.md LICENSE HOOK_INVENTORY.md THIRD_PARTY_NOTICES.md
    DESTINATION d2rloader/plugins/custom-loot-filter CONFIGURATIONS Release)
install(FILES examples/premade-filters/FILTERS.md
    DESTINATION d2rloader/plugins/custom-loot-filter CONFIGURATIONS Release)
install(DIRECTORY docs/screenshots DESTINATION d2rloader/plugins/custom-loot-filter/docs CONFIGURATIONS Release)
install(FILES tools/add_pause_button.py
    DESTINATION d2rloader/plugins/custom-loot-filter/tools CONFIGURATIONS Release)
install(FILES examples/pause-menu-row.json
    DESTINATION d2rloader/plugins/custom-loot-filter/examples CONFIGURATIONS Release)

# Export distributable HTML preview assets into the mod during installation.
# Python/Pillow are packaging dependencies only; ordinary DLL builds do not
# execute the exporter and the game still uses its embedded sprite resources.
configure_file(cmake/InstallSpritePreviews.cmake.in generated/InstallSpritePreviews.cmake @ONLY)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/generated/InstallSpritePreviews.cmake" CONFIGURATIONS Release)
install(FILES resources/custom-sounds-README.md DESTINATION d2rloader/custom-sounds/custom-loot-filter RENAME README.md CONFIGURATIONS Release)

install(FILES resources/custom-sprites-README.md
    DESTINATION d2rloader/custom-sprites RENAME README.md CONFIGURATIONS Release)

set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME custom-loot-filter)
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
include(CPack)
