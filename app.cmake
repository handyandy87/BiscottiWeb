# What Biscotti Web adds to the web app build in mk/webapp: the engine's code area type and its
# budgets, the 3D Mii's files built for size, the version and commit the About page and Settings
# show, and the layouts it draws, named by the headers in src/ui.
# The web app rules live in mk/webapp beside the tree's common folder.
target_include_directories(${APP_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../common/last-game"
    "${ENGINE_DIR}/webtest" "${DEVKITPRO}/wut/usr/include")
# MiiPack inflates with the portlibs zlib the app links, and only it needs that header.
set_source_files_properties("${APP_DIR}/src/MiiPack.cpp" PROPERTIES INCLUDE_DIRECTORIES "${DEVKITPRO}/portlibs/ppc/include")
# The 3D Mii's files are parsed once at the start and posed in about a microsecond a frame, so they
# build for size: they'd take the code area past its budget at -O2.
foreach(source Bfres Mii3D MiiBodyFiles MiiFigure MiiPack MiiSkeleton)
    set_source_files_properties("${APP_DIR}/src/${source}.cpp" PROPERTIES COMPILE_OPTIONS -Os)
endforeach()

# The regexp JIT takes about 0.15 MiB of the code area, the site icons and sounds about 0.1, the
# baseline JIT about 1.4 more, and the DFG about 3.2 more again. The app builds with the DFG, so
# CODEAREA_DFG_BUDGET_MIB is the one that counts. Each is the linked size rounded up, plus 1.0 MiB,
# then 1.0 less for the OpenSSL and SQLite cuts and JSC's cold directories at -Os, which ffmpeg_set
# gives back when they're off. Raising one past 58 needs a look at what grew.
set(CODEAREA_TYPE engine)
set(CODEAREA_BUDGET_MIB 52.0)
set(CODEAREA_JIT_BUDGET_MIB 53.2)
set(CODEAREA_DFG_BUDGET_MIB 56.8)

# The version from src/AppInfo.h without its v, and the commit this configure ran on.
file(READ "${APP_DIR}/src/AppInfo.h" app_info)
string(REGEX MATCH "(^|\n)WEBAPP_VERSION\\(\"v([0-9]+\\.[0-9]+\\.[0-9]+)\"\\);(\r?\n|$)" version_line "${app_info}")
if(NOT version_line)
    message(FATAL_ERROR "src/AppInfo.h has no WEBAPP_VERSION(\"vX.Y.Z\") line")
endif()
set(BISCOTTI_WEB_VERSION "${CMAKE_MATCH_2}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${APP_DIR}/src/AppInfo.h")
# The release build runs as root over a checkout another user owns, and git won't read one of those
# unless safe.directory allows it.
execute_process(COMMAND git -c safe.directory=* describe --always --dirty --abbrev=8
    WORKING_DIRECTORY "${APP_DIR}" OUTPUT_VARIABLE BISCOTTI_WEB_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT BISCOTTI_WEB_COMMIT)
    set(BISCOTTI_WEB_COMMIT "unknown")
endif()
target_compile_definitions(${APP_NAME} PRIVATE BISCOTTI_WEB_VERSION="${BISCOTTI_WEB_VERSION}" BISCOTTI_WEB_COMMIT="${BISCOTTI_WEB_COMMIT}")

# The layouts Biscotti Web draws: a name header for each in src/ui, which gen_header.py --names
# writes, and LayoutList.h naming them. The layouts and their textures are read from the browser
# title at start. The bookmark book's Start Page button is StartPage_2, which names itself
# StartPage, so the start page's own StartPage layout stays out.
set(UI_LAYOUTS MainDrc DummyTopBarDrc Bg Desk TopBar Toolbar Canvas Tab BtnTab BtnTabAdd MainTv ProgBarTv InformationBoard
    BookmarkPanel_01 BookCover BookCoverL BookCoverR BookPageL BookPageR BtnBm StartPage_2 ToolbarBm
    BetweenIndicator_00 BetweenIndicator_01 Curtain CurtainReminder TouchMark TouchEffectMDrc TouchEffectMTv TouchEffectSDrc TouchEffectSTv AppLoading APD HomeNixSign
    Loupe LoupeFrame LoupeRailDrc LoupeRailTv MiiTipsDrc
    DEditBm DialogTitle BtnDialog_00 BtnDeleteBm WdwText1Line WdwText2Line
    DialogBase MaskBlack
    Config ConfigProxy ConfigPassword Title_00 BtnBasic_00 BtnCheck_01 BtnHelp BtnCornerLB BtnCornerRB BtnScrollBar_01 WdwCheck
    WdwTextProxy
    ToolbarMv LoadingIcon CanvasMpInline ScrollIndicatorDrc ScrollIndicatorTv
    DropdownList BtnDropdownList BtnScrollBar_00 ContextMenu ToolbarIv CanvasIv
    NodeFrameFocused ToolbarRs DropShadowDrc DropShadowTv DummyProgBarTv
    NodeFrameMouse SelectFrameDrc SpotLight Effect TextSWKBDdecorCursor UniversalPanes
    InlineInput InlineInputOverlay BtnSwkbdInlineCopipe
    ToolbarMnl Toc TocItem TocCloseButton Curtain_2)
set(UI_NAMES "${APP_DIR}/src/ui")
set(UI_DIR "${CMAKE_CURRENT_BINARY_DIR}/ui")
set(UI_HEADERS "${UI_NAMES}/BrowserUi.h")
set(LAYOUT_INCLUDES "")
set(LAYOUT_ENTRIES "")
foreach(layout IN LISTS UI_LAYOUTS)
    list(APPEND UI_HEADERS "${UI_NAMES}/${layout}.h")
    string(APPEND LAYOUT_INCLUDES "#include \"${layout}.h\"\n")
    string(APPEND LAYOUT_ENTRIES "    &browser_ui::${layout}::kLayout,\n")
endforeach()
file(CONFIGURE OUTPUT "${UI_DIR}/LayoutList.h" CONTENT "// The layouts Biscotti Web draws, written by its app.cmake.
#pragma once

@LAYOUT_INCLUDES@
namespace BiscottiWeb {

inline const browser_ui::Layout* const kPackagedLayouts[] = {
@LAYOUT_ENTRIES@};

} // namespace BiscottiWeb
" @ONLY)
target_sources(${APP_NAME} PRIVATE ${UI_HEADERS})
target_include_directories(${APP_NAME} PRIVATE "${UI_NAMES}" "${UI_DIR}")

# The web app build's boot picture and app sounds stay out of the link: Biscotti Web has no boot
# screens and plays its sounds through its own bank, and the code area has little room left.
set_source_files_properties("${ENGINE_DIR}/present/BootImage.cpp" "${ENGINE_DIR}/present/AppSounds.cpp"
    PROPERTIES HEADER_FILE_ONLY ON)
