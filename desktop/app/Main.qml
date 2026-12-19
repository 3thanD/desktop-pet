import QtQuick
import Quickshell

// Windows entry point (the Omarchy one is Pet.qml). Lives in qrc:/pet/ next to
// the shared PetCore.qml & co. `petHostUrl` and `petPluginDir` come from main.cpp:
// the host is hosts/WindowsHost.qml when it was built in, else null (built-in
// palette); pluginDir is the exe's folder (helper.py calls are rewritten to
// pet-helper.exe by the compat Process).
ShellRoot {
  Loader {
    id: hostLoader
    active: petHostUrl !== ""
    source: petHostUrl
  }

  PetCore {
    host: hostLoader.item
    pluginDir: petPluginDir
  }
}
