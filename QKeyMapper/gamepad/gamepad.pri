INCLUDEPATH += $$PWD $$PWD/../SDL3/include

DEFINES += SDL_SUPPORTED

win32* {
    DEFINES += SDL_WIN
    DEFINES += SDL_MAIN_HANDLED
}

win32-msvc* {
    equals(QT_ARCH, x86_64)|contains(QMAKE_TARGET.arch, x86_64)|contains(DEFINES, WIN64) {
        LIBS += -L$$PWD/../SDL3/lib/x64 -lSDL3
    } else {
        LIBS += -L$$PWD/../SDL3/lib/x86 -lSDL3
    }
}

HEADERS += \
    $$PWD/qkm_gamepad_types.h \
    $$PWD/qkm_gamepad_manager.h

SOURCES += \
    $$PWD/qkm_gamepad_manager.cpp

RESOURCES += \
    $$PWD/gamepad_db.qrc
