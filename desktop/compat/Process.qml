import QtQml
import Quickshell.Io

// Quickshell.Io Process (compat). `stdout` / `stderr` are declared here rather
// than in C++ because both names are C macros on MSVC (see io.h).
QsCompatProcess {
  property QtObject stdout: null
  property QtObject stderr: null
}
