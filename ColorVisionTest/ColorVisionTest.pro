QT += widgets
CONFIG += c++17
TEMPLATE = app
TARGET = ColorVisionTest

SOURCES += src/main.cpp src/bank.cpp src/window.cpp
HEADERS += src/bank.h src/window.h

bankData.prefix = /banks
bankData.base = $$PWD/banks
bankData.files = $$bankData.base
RESOURCES += bankData
# Refresh embedded resources when a bank is added or a manifest changes.
bankFiles = $$files($$bankData.base/*, true)
QMAKE_INTERNAL_INCLUDED_FILES += $$bankData.base $$find(bankFiles, /manifest\.json$)

msvc: QMAKE_CXXFLAGS += /utf-8
