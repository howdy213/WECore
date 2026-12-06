# @file WECore.pro
# @brief Qt project file for the WECore shared library.
#
# Builds the core framework library (wecore) with all plugin, widget,
# service, and configuration components.
#
# @author howdy213
# @date 2026-05-01
# @version 2.0.0
#
# Copyright 2025-2026 howdy213
# Licensed under the Apache License, Version 2.0
QT += widgets statemachine
# The single instance guard uses QLocalServer/QLocalSocket for argument
# forwarding between processes.
QT += network
# The plugin packager uses Qt's private zip reader/writer. Private modules only
# add include paths; the symbols themselves live in Qt6Core, and no private
# header is exposed through WECore's public headers.
QT += core-private
TARGET = wecore
TEMPLATE = lib

# Export the WE_EXPORT macro when building the library.
DEFINES += WE_LIBRARY

LIBS += -luser32 -lshell32 -lole32 -luuid

win32 {
    CONFIG(debug, debug|release) {
        DESTDIR = ../../src/debug
    } else {
        DESTDIR = ../../src/release
    }
}

INCLUDEPATH += include
include(WECore.pri)

HEADERS += \
    include/WECore/config/WConfig.h \
    include/WECore/config/WConfigDataAction.h \
    include/WECore/config/WConfigDataArray.h \
    include/WECore/config/WConfigDataBase.h \
    include/WECore/config/WConfigDataBool.h \
    include/WECore/config/WConfigDataDef.h \
    include/WECore/config/WConfigDataDouble.h \
    include/WECore/config/WConfigDataInt.h \
    include/WECore/config/WConfigDataObject.h \
    include/WECore/config/WConfigDataSelect.h \
    include/WECore/config/WConfigDataString.h \
    include/WECore/config/WConfigDef.h \
    include/WECore/config/WConfigDocument.h \
    include/WECore/config/WConfigEditorAction.h \
    include/WECore/config/WConfigEditorArray.h \
    include/WECore/config/WConfigEditorBase.h \
    include/WECore/config/WConfigEditorBool.h \
    include/WECore/config/WConfigEditorDef.h \
    include/WECore/config/WConfigEditorCustom.h \
    include/WECore/config/WConfigEditorDouble.h \
    include/WECore/config/WConfigEditorInt.h \
    include/WECore/config/WConfigEditorObject.h \
    include/WECore/config/WConfigEditorSelect.h \
    include/WECore/config/WConfigEditorString.h \
    include/WECore/config/WConfigCustomBuiltins.h \
    include/WECore/config/WConfigCustomType.h \
    include/WECore/config/WConfigDataCustom.h \
    include/WECore/config/WConfigGroupWidget.h \
    include/WECore/config/WConfigItemInfo.h \
    include/WECore/config/WConfigItemWidget.h \
    include/WECore/config/WConfigLayout.h \
    include/WECore/config/WConfigRef.h \
    include/WECore/config/WConfigStorage.h \
    include/WECore/config/WConfigTemplate.h \
    include/WECore/config/WConfigViewer.h \
    include/WECore/config/WConfigWidget.h \
    include/WECore/config/WCoreSettings.h \
    include/WECore/config/urlschemeconfig.h \
    include/WECore/def/wedef.h \
    include/WECore/utils/wpath.h \
    include/WECore/utils/wshellexecute.h \
    include/WECore/utils/wshortcut.h \
    include/WECore/metadata/wmetadata.h \
    include/WECore/metadata/wmetadocument.h \
    include/WECore/plugin/wplugin.h \
    include/WECore/plugin/wpluginconfigmanager.h \
    include/WECore/plugin/wpluginconfigwidget.h \
    include/WECore/plugin/wplugininterface.h \
    include/WECore/plugin/wpluginloader.h \
    include/WECore/plugin/wpluginmanager.h \
    include/WECore/plugin/wpluginmessage.h \
    include/WECore/plugin/wpluginmetaschema.h \
    include/WECore/plugin/wpluginpackager.h \
    include/WECore/plugin/wpluginrecovery.h \
    include/WECore/plugin/wpluginscanner.h \
    include/WECore/plugin/wpluginstatemachine.h \
    include/WECore/plugin/wpluginwatcher.h \
    include/WECore/plugin/wvirtualplugin.h \
    include/WECore/service/wserviceregistry.h \
    include/WECore/service/wserviceproxy.h \
    include/WECore/service/wuipageservice.h \
    include/WECore/style/wstyle.h \
    include/WECore/style/wdefaultstyle.h \
    include/WECore/style/wfluentstyle.h \
    include/WECore/style/wqssstyle.h \
    include/WECore/style/wskystyle.h \
    include/WECore/system/winstanceguard.h \
    include/WECore/system/wautostart.h \
    include/WECore/system/wlocalserver.h \
    include/WECore/system/wurlscheme.h \
    include/WECore/we/we.h \
    include/WECore/we/webase.h \
    include/WECore/we/webasedata.h \
    include/WECore/we/weclass.h \
    include/WECore/widget/wwidgetmanager.h

SOURCES += \
    src/config/WConfig.cpp \
    src/config/WConfigDataAction.cpp \
    src/config/WConfigDataArray.cpp \
    src/config/WConfigDataBase.cpp \
    src/config/WConfigDataBool.cpp \
    src/config/WConfigDataDouble.cpp \
    src/config/WConfigDataInt.cpp \
    src/config/WConfigDataObject.cpp \
    src/config/WConfigDataSelect.cpp \
    src/config/WConfigDataString.cpp \
    src/config/WConfigDef.cpp \
    src/config/WConfigDocument.cpp \
    src/config/WConfigEditorAction.cpp \
    src/config/WConfigEditorArray.cpp \
    src/config/WConfigEditorBase.cpp \
    src/config/WConfigEditorBool.cpp \
    src/config/WConfigEditorDouble.cpp \
    src/config/WConfigEditorInt.cpp \
    src/config/WConfigEditorObject.cpp \
    src/config/WConfigEditorSelect.cpp \
    src/config/WConfigEditorString.cpp \
    src/config/WConfigEditorCustom.cpp \
    src/config/WConfigCustomType.cpp \
    src/config/WConfigDataCustom.cpp \
    src/config/WConfigCustomBuiltins.cpp \
    src/config/WConfigGroupWidget.cpp \
    src/config/WConfigItemWidget.cpp \
    src/config/WConfigRef.cpp \
    src/config/WConfigStorage.cpp \
    src/config/WConfigTemplate.cpp \
    src/config/WConfigViewer.cpp \
    src/config/WConfigWidget.cpp \
    src/config/WCoreSettings.cpp \
    src/config/urlschemeconfig.cpp \
    src/metadata/wmetadocument.cpp \
    src/utils/wpath.cpp \
    src/utils/wshellexecute.cpp \
    src/utils/wshortcut.cpp \
    src/plugin/wplugin.cpp \
    src/plugin/wpluginconfigmanager.cpp \
    src/plugin/wpluginconfigwidget.cpp \
    src/plugin/wpluginloader.cpp \
    src/plugin/wpluginmanager.cpp \
    src/plugin/wpluginmetaschema.cpp \
    src/plugin/wpluginpackager.cpp \
    src/plugin/wpluginrecovery.cpp \
    src/plugin/wpluginscanner.cpp \
    src/plugin/wpluginstatemachine.cpp \
    src/plugin/wpluginwatcher.cpp \
    src/plugin/wvirtualplugin.cpp \
    src/service/wserviceproxy.cpp \
    src/service/wserviceregistry.cpp \
    src/style/wstyle.cpp \
    src/style/wdefaultstyle.cpp \
    src/style/wfluentstyle.cpp \
    src/style/wqssstyle.cpp \
    src/style/wskystyle.cpp \
    src/system/winstanceguard.cpp \
    src/system/wautostart.cpp \
    src/system/wlocalserver.cpp \
    src/system/wurlscheme.cpp \
    src/we/we.cpp \
    src/we/webase.cpp \
    src/we/webasedata.cpp \
    src/we/weclass.cpp \
    src/widget/wwidgetmanager.cpp

# Icons the built-in styles reference from their sheets (the drop-down / spin
# arrow glyphs of the Sky look, in its light and dark variant), embedded as
# ":/wecore/icons/...".
RESOURCES += \
    resources/wecore.qrc

# Run lupdate / lrelease from Qt Creator (Tools > External > Linguist) to
# regenerate the .ts and build the .qm from it.
TRANSLATIONS += \
    translations/WECore_zh_CN.ts

# Build the .qm files and embed them into the library resources as
# ":/i18n/WECore_<locale>.qm", so the application can load them at runtime.
CONFIG += lrelease embed_translations