TEMPLATE = app
TARGET = QKeyMapperViGEmFeeder
CONFIG += console c++17 release force_debug_info
CONFIG -= qt debug debug_and_release app_bundle
DESTDIR = release

QKM_PRODUCT_ROOT = $$clean_path($$PWD/../..)
INCLUDEPATH += $$QKM_PRODUCT_ROOT/ViGEm/include

DEFINES += UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN VIGEM_DYNAMIC
QMAKE_CXXFLAGS += /utf-8 /W3
QMAKE_LFLAGS += /MANIFESTUAC:\"level=\'asInvoker\' uiAccess=\'false\'\"

contains(QT_ARCH, i386) {
    LIBS += -L$$QKM_PRODUCT_ROOT/ViGEm/lib/x86 -lViGEmClient
} else {
    LIBS += -L$$QKM_PRODUCT_ROOT/ViGEm/lib/x64 -lViGEmClient
}
LIBS += -lsetupapi

SOURCES += $$PWD/vigem_feeder.cpp
