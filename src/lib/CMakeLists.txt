set(winui3style_public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style/winui3style.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style/winui3backdrop.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style/winui3icons.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style/toggleswitch.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style/settingscard.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style/animatedstack.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style/navigationview.h
)

set(winui3style_sources
    winui3style.cpp
    winui3interactions_p.h
    winui3interactions_p.cpp
    winui3buttons_p.h
    winui3buttons_p.cpp
    winui3animations_p.h
    winui3animations_p.cpp
    winui3menus_p.h
    winui3menus_p.cpp
    winui3paint_p.h
    winui3paint_p.cpp
    winui3paintmemo_p.h
    winui3paintmemo_p.cpp
    winui3geometry_p.h
    winui3geometry_p.cpp
    winui3density_p.h
    winui3style_contracts_p.h
    winui3style_contracts_p.cpp
    winui3theme_p.h
    winui3theme_p.cpp
    winui3appearancewatcher_p.h
    winui3appearancewatcher_p.cpp
    winui3style_properties_p.h
    winui3itemvieweditors_p.h
    winui3itemvieweditors_p.cpp
    winui3frameproperties_p.h
    winui3frameproperties_p.cpp
    winui3helpers_p.h
    winui3surfaces_p.h
    winui3surfaces_p.cpp
    winui3dialogs_p.h
    winui3dialogs_p.cpp
    winui3slidertooltip_p.h
    winui3slidertooltip_p.cpp
    winui3lineedithelpers_p.h
    winui3lineedithelpers_p.cpp
    winui3popupsurface_p.h
    winui3popupsurface_p.cpp
    winui3complex_p.h
    winui3complex_p.cpp
    winui3complex_editors_p.h
    winui3complex_editors_p.cpp
    winui3complex_rangecontrols_p.h
    winui3complex_rangecontrols_p.cpp
    winui3complex_toolgroup_p.h
    winui3complex_toolgroup_p.cpp
    winui3complex_mdi_p.h
    winui3complex_mdi_p.cpp
    winui3viewrenderers_p.h
    winui3viewrenderers_p.cpp
    winui3tokens_p.h
    winui3settingscardmotion_p.h
    navigationview_p.h
    navigationview_p.cpp
    winui3backdrop_p.h
    winui3backdrop.cpp
    winui3icons_p.h
    winui3icons.cpp
    toggleswitch.cpp
    settingscard.cpp
    animatedstack.cpp
    navigationview.cpp
)

option(WINUI3STYLE_STATIC
       "Build the style as a static library (self-contained plugin DLL)" OFF)
if(WINUI3STYLE_STATIC)
    set(WINUI3STYLE_LIBRARY_TYPE STATIC)
    # Static consumers and the plugin embed the implementation, so no export
    # or import decoration is needed on the symbols.
    set(_winui3style_impl_define WINUI3STYLE_STATIC)
else()
    set(WINUI3STYLE_LIBRARY_TYPE SHARED)
    # The shared implementation DLL exports its symbols for tests and other
    # internal consumers that link WinUI3::Widgets.
    set(_winui3style_impl_define WINUI3STYLE_LIBRARY)
endif()

# Compile the implementation exactly once. The same object files are consumed
# by WinUI3::Widgets (for tests/internal targets) and by the style plugin.
# Embedding them in the MODULE makes qwinui3style.dll self-contained, so a
# normal Qt plugin deployment needs only that project DLL plus Qt's runtime
# dependencies (issue #70). A consumer that links WinUI3::Widgets directly is
# unaffected and still gets the shared library in the default build.
add_library(winui3style_impl OBJECT
    ${winui3style_public_headers}
    ${winui3style_sources}
)
# These objects are linked into both the SHARED winui3style library and the
# MODULE style plugin. OBJECT targets default to non-PIC, which makes TLS
# relocations (e.g. the thread_local token cache) use the local-exec model and
# breaks the shared link with "local-exec is incompatible with -shared".
set_target_properties(winui3style_impl PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(winui3style_impl PRIVATE ${_winui3style_impl_define})
target_include_directories(winui3style_impl
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(winui3style_impl
    PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Widgets
    PRIVATE $<BUILD_INTERFACE:winui3style_warnings>
)
if(WIN32)
    target_link_libraries(winui3style_impl PRIVATE advapi32 dwmapi user32)
endif()

add_library(winui3style ${WINUI3STYLE_LIBRARY_TYPE}
    $<TARGET_OBJECTS:winui3style_impl>
)

add_library(WinUI3::Widgets ALIAS winui3style)

if(WINUI3STYLE_STATIC)
    target_compile_definitions(winui3style PUBLIC WINUI3STYLE_STATIC)
endif()
target_include_directories(winui3style
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(winui3style PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Widgets)

# Keep warning policy private to the library; consumers do not inherit it.
# BUILD_INTERFACE keeps the helper out of install(EXPORT): a STATIC
# winui3style would otherwise drag it into WinUI3StyleTargets as a
# $<LINK_ONLY:> dependency and fail generation ("requires target
# winui3style_warnings that is not in any export set").
target_link_libraries(winui3style PRIVATE $<BUILD_INTERFACE:winui3style_warnings>)

if(WIN32)
    target_link_libraries(winui3style PRIVATE advapi32 dwmapi user32)
endif()

set_target_properties(winui3style PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    DEBUG_POSTFIX d
    EXPORT_NAME Widgets
)

include(GNUInstallDirs)
install(TARGETS winui3style EXPORT WinUI3StyleTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT Runtime
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT Runtime
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT Runtime
)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../include/winui3style
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    COMPONENT Development
)
