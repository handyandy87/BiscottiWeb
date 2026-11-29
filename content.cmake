# Biscotti Web's /vol/content on top of what the web app build packs: the start, Image Share and
# manual pages, the About page with the version, commit and NOTICE filled in, and the media,
# features, input and JS tier test pages. The console browser's look is read from its title on the
# console at run time. BISCOTTI_WEB_PACK_NINTENDO_ASSETS packs a copy of it from the browser UI kit
# too, under ui/, browser/ and mediaplayer/, the packed source BISCOTTI_WEB_NATIVE_ASSETS picks
# between; a build to hand out leaves it off. The Menu icon comes from branding/, and with no boot
# screens the app draws its own first frame.
configure_file("${APP_DIR}/start.html" "${CONTENT_DIR}/start.html" COPYONLY)
# The page the Image Share bookmark shows until imageshare.url names an address.
configure_file("${APP_DIR}/imageshare.html" "${CONTENT_DIR}/imageshare.html" COPYONLY)
configure_file("${APP_DIR}/manual.html" "${CONTENT_DIR}/manual.html" COPYONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${APP_DIR}/about.html" "${APP_DIR}/NOTICE" "${APP_DIR}/make-about.py")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${APP_DIR}/make-about.py" "${APP_DIR}/about.html" "${APP_DIR}/NOTICE"
        "${BISCOTTI_WEB_VERSION}" "${BISCOTTI_WEB_COMMIT}" "${CONTENT_DIR}/about.html"
    COMMAND_ERROR_IS_FATAL ANY)
foreach(pages media features input js-tier)
    file(GLOB TEST_PAGES CONFIGURE_DEPENDS "${APP_DIR}/testpages/${pages}/*")
    file(COPY ${TEST_PAGES} DESTINATION "${CONTENT_DIR}/testpages/${pages}")
endforeach()
configure_file("${ENGINE_DIR}/webshared/cache-shim.js" "${CONTENT_DIR}/testpages/features/cache-shim.js" COPYONLY)
# The visualizer's source, same-origin with the page so a Web Audio graph may read it.
configure_file("${ENGINE_DIR}/media/test/tone.aac" "${CONTENT_DIR}/testpages/media/tone.aac" COPYONLY)
configure_file("${ENGINE_DIR}/bench/wasm.js" "${CONTENT_DIR}/testpages/media/wasm.js" COPYONLY)
set(APP_ICON "${APP_DIR}/branding/icon.png")
set(APP_NO_SPLASH ON)

set(UI_KIT "${APP_DIR}/../../reference/browser-ui" CACHE PATH "the browser UI kit")
option(BISCOTTI_WEB_PACK_NINTENDO_ASSETS "pack the console browser's own files from the browser UI kit into the wuhb" OFF)
if(BISCOTTI_WEB_PACK_NINTENDO_ASSETS)
    # Every layout's own BFLYT, BFLAN and BFLIM files under ui/, and Skin.dat, UserCss.dat, the
    # error page and the bookmark globe under browser/.
    configure_file("${UI_KIT}/vendor/layouts/BmStartPage/timg/DummyFavicon^o.png" "${CONTENT_DIR}/browser/DummyFavicon.png" COPYONLY)
    file(COPY "${UI_KIT}/vendor/layouts" DESTINATION "${CONTENT_DIR}/ui" FILES_MATCHING PATTERN "*.bflim" PATTERN "*.bflyt" PATTERN "*.bflan")
    # The two digit fonts under the names the title's pack gives them: M is the 64 px one, L the
    # 120 px one.
    configure_file("${UI_KIT}/vendor/fonts/initial_086000.bffnt" "${CONTENT_DIR}/font/barimonoM.bffnt" COPYONLY)
    configure_file("${UI_KIT}/vendor/fonts/initial_09a000.bffnt" "${CONTENT_DIR}/font/barimonoL.bffnt" COPYONLY)
    # The 13 message packs, for the browser's own text in the console's language.
    file(COPY "${UI_KIT}/vendor/messages/" DESTINATION "${CONTENT_DIR}/browser/messages" FILES_MATCHING PATTERN "*.msbt")
    file(COPY "${UI_KIT}/vendor/browser/Skin.dat" "${UI_KIT}/vendor/browser/UserCss.dat" "${UI_KIT}/vendor/browser/error.html"
        DESTINATION "${CONTENT_DIR}/browser")
    # The browser's button and page sounds, packed from its sound archive into mono 16-bit samples.
    # UiSounds.h names the same events.
    set(UI_SOUNDS SE_CMN_TOUCH_ON SE_CMN_TOUCH_CANCEL SE_SF_BTN_TOUCHOFF SE_SF_FAV_TOUCHOFF SE_SF_TAB_TOUCHOFF SE_SF_ADDTAB_TOUCHOFF
        SE_SF_DELTAB_TOUCHOFF SE_SF_PREV SE_SF_NEXT SE_SF_FAV_PAGE SE_SF_ZOOM_UP SE_SF_ZOOM_DOWN SE_SF_ZOOM_UP_LIMIT SE_SF_ZOOM_DOWN_LIMIT
        SE_SF_TAPZOOM_UP SE_SF_TAPZOOM_DOWN SE_BAR_BTN_TOUCH_OFF SE_BAR_BTN_CHECK_TOUCH_OFF SE_BAR_BTN_FINISH_TOUCH_OFF
        SE_BAR_DECIDE_TOUCH_OFF SE_BAR_CANCEL_TOUCH_OFF SE_BAR_ERROR_APPEAR SE_SF_FAV_SET SE_SF_FAV_UNSET SE_SF_CANCEL_TOUCHOFF
        SE_SURF_CURTAINOPEN_C SE_SURF_CURTAINCLOSE_E SE_SF_COPY_TOUCHOFF SE_BAR_SCROLLBAR_SELECT SE_BAR_WAITING
        SE_SF_WSEARCH_TOUCHOFF SE_SF_WSEARCH_ADDTAB SE_SF_DRUM_LP SE_SF_DRUMHIT SE_SF_TOUCH_ON SE_SURF_CURTAINOPEN_E
        SE_SF_TOUCHCANCEL SE_BAR_SCROLL SE_BAR_SCROLL_END SE_BAR_SCROLL_MSG
        SE_SURF_SELECTNG SE_SF_FAV_PICKUP SE_SF_VW_TVNOMI SE_SF_VW_TVNOMI2
        SE_BAR_BTN_ZOOM_IN_TOUCH_OFF SE_BAR_BTN_ZOOM_OUT_TOUCH_OFF)
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${UI_KIT}/tools/sound_pack.py" "${UI_KIT}/vendor/sound/wiiu_surf.bfsar"
            "${CONTENT_DIR}/browser/sounds.bin" --only ${UI_SOUNDS}
        RESULT_VARIABLE SOUNDS_PACKED OUTPUT_QUIET)
    if(NOT SOUNDS_PACKED EQUAL 0)
        message(FATAL_ERROR "sound_pack.py couldn't pack the browser's sounds")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${UI_KIT}/tools/sound_pack.py" "${UI_KIT}/vendor/sound/wiiu_surf.bfsar")
    # The media player's speaker picture, which the video controls draw in a video with no picture.
    file(COPY "${UI_KIT}/../browser-player-ui/vendor/mediaplayer/AudioOnly.gtx" DESTINATION "${CONTENT_DIR}/mediaplayer")
else()
    # The content is all in place by now, and the wuhb packs it as it is. Where the UI kit is here,
    # its files are checked by their bytes too, and everywhere by their names.
    set(VENDORS "")
    foreach(vendor "${UI_KIT}/vendor" "${UI_KIT}/../browser-player-ui/vendor")
        if(IS_DIRECTORY "${vendor}")
            list(APPEND VENDORS "${vendor}")
        endif()
    endforeach()
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${APP_DIR}/check-content.py" "${CONTENT_DIR}" ${VENDORS}
        RESULT_VARIABLE CONTENT_CLEAN)
    if(NOT CONTENT_CLEAN EQUAL 0)
        message(FATAL_ERROR "the content holds the console browser's own files, with BISCOTTI_WEB_PACK_NINTENDO_ASSETS off")
    endif()
endif()
