cmake_minimum_required(VERSION 3.19)
project(EmbroideryStudio LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

qt_add_executable(EmbroideryStudio
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    designcanvas.h
    designcanvas.cpp
    embroideryobject.h
    embroideryobject.cpp
    stitchengine.h
    stitchengine.cpp
    dstexporter.h
    dstexporter.cpp
    wilcomembreader.h
    wilcomembreader.cpp
    dstreader.h
    dstreader.cpp
    expreader.h
    expreader.cpp
    jefreader.h
    jefreader.cpp
    pesreader.h
    pesreader.cpp
    vp3reader.h
    vp3reader.cpp
    husreader.h
    husreader.cpp
)

target_link_libraries(EmbroideryStudio
    PRIVATE
        Qt::Core
        Qt::Widgets
)

install(TARGETS EmbroideryStudio
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET EmbroideryStudio
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
