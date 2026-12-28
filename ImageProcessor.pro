QT       += core gui widgets

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

SOURCES += \
    main.cpp \
    imageprocessor.cpp \
    imagetransform.cpp \
    histogramwindow.cpp \
    mouseevent.cpp \
    mousecanvas.cpp

HEADERS += \
    imageprocessor.h \
    imagetransform.h \
    histogramwindow.h \
    mouseevent.h \
    mousecanvas.h
