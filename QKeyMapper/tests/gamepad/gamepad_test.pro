QKM_PRODUCT_ROOT = $$clean_path($$PWD/../..)
include($$QKM_PRODUCT_ROOT/QKeyMapper.pro)
TARGET = QKeyMapperGamepadTest
CONFIG += console
RC_FILE =
QMAKE_LFLAGS -= /MANIFESTUAC:\"level=\'requireAdministrator\' uiAccess=\'false\'\"
QMAKE_LFLAGS += /MANIFESTUAC:\"level=\'asInvoker\' uiAccess=\'false\'\"
SOURCES -= main.cpp
DEFINES += QKM_IBINPUT_OUTPUT_PROBE

for(qkmFileVariable, $$list(SOURCES HEADERS FORMS RESOURCES RC_FILE DISTFILES TRANSLATIONS)) {
    qkmFiles = $$eval($$qkmFileVariable)
    qkmAbsoluteFiles =
    for(qkmFile, qkmFiles) {
        qkmAbsoluteFiles += $$quote($$absolute_path($$qkmFile, $$QKM_PRODUCT_ROOT))
    }
    eval($$qkmFileVariable = $$qkmAbsoluteFiles)
}
INCLUDEPATH += $$QKM_PRODUCT_ROOT
SOURCES += $$PWD/../ibinput/native_output_probe.cpp
HEADERS += $$PWD/../ibinput/native_output_probe.h
SOURCES += $$PWD/test_gamepad.cpp
LIBS += -lshell32
