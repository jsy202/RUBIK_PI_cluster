# Regression guard: the cost of a UI flush must not grow with the number of samples processed.
# Builds against the application sources in APP_SRC (default: the repository root), e.g.
#   qmake APP_SRC=/src/validation/blind_diagnosis/app_seeded tst_flushcost.pro
QT       += core gui widgets serialport testlib
CONFIG   += console c++17 testcase
CONFIG   -= app_bundle
TARGET    = tst_flushcost
TEMPLATE  = app
isEmpty(APP_SRC): APP_SRC = $$PWD/../..
INCLUDEPATH += $$APP_SRC
HEADERS  += $$APP_SRC/mainwindow.h $$APP_SRC/timestamplabel.h $$APP_SRC/rpmparser.h
SOURCES  += tst_flushcost.cpp $$APP_SRC/mainwindow.cpp
FORMS    += $$APP_SRC/mainwindow.ui
