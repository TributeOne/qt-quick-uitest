# 0003: An app declares its scenario program with one CMake function

Status: accepted

## Context

A scenario program is built in two ways. On a desktop it is a plain executable that reads
its scenario files from the source tree. On an iPhone nobody can read the source tree: the
files must be embedded as a resource, the program is an app bundle of its own, and the
static Qt links its QML plugins only for the folders the import scanner is told about (the
scenarios, the app's QML and the harness's QML).

The app the harness came from wrote all of this in its own CMake file. A second app would
copy it, and the part about the import scanner is easy to get wrong without a message.

An `Info.plist` template of the harness's own, to give the bundle a display name, was
considered. It would be a changed copy of Qt's template and so code from another project.

## Decision

- The harness has one CMake function, `quickuitest_add_scenarios`, in
  `cmake/QuickUiTestScenarios.cmake`. It creates the target, links the harness and Qt Quick
  Test, sets `QUICK_TEST_SOURCE_DIR`, embeds the scenario files on an iPhone and names the
  import scanner's folders.
- The app passes what is its own: its sources, the folder of its scenarios, its QML folders
  and, for an iPhone, its bundle id.
- The harness ships no `Info.plist`. An app that wants its own passes it with `INFO_PLIST`;
  without one Qt's template is used and the bundle shows the target's name.
- The signing team is not an argument. It comes from the command line of the app's build
  (`CMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM`), which a start script fills from a local
  settings file.

## Consequences

- The function is global once the harness's directory was added, as CMake functions are;
  nothing else of the fetching project changes.
- The app still links its own QML modules to the target and says
  `Q_IMPORT_QML_PLUGIN(QuickUiTestPlugin)` in its main file.
- On an iPhone a changed scenario needs a build; on a desktop it does not.
- The repo holds no code derived from Qt's templates.
