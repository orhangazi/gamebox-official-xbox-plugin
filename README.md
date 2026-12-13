# GameBOX official Xbox PC plugin

Windows x64 adapter for [GameBOX Plugin API 1](https://github.com/orhangazi/gamebox-plugin-sdk). Uses the GameBOX Qt runtime, Windows package APIs and the Xbox PC client. No separate downloader is bundled.

## Build and check

Use Visual Studio 2022, a Windows SDK with C++/WinRT, CMake and Qt 6.8.3 MSVC x64 (Core and Network). Set CMAKE_PREFIX_PATH to the Qt installation and add its bin directory to PATH.

~~~powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
python test_package.py build/Release/xbox/plugin.exe
cpack --config build/CPackConfig.cmake -C Release -B build
~~~

Smoke checks run offline without opening Xbox or installing a game. The host builds a separate integration test target with GAMEBOX_XBOX_FIXTURE. Keep this flag off for distribution.

## Integration

GameBOX handles Microsoft sign-in and refresh storage. For getLibrary it holds a temporary 65536-byte QSharedMemory segment named gamebox-xbox- followed by 32 random hexadecimal digits. The plugin reads the session from memory for the duration of that request. Never log authorization headers. The request includes the Xbox account ID. The adapter retrieves paged TitleHub activity and resolves current-user package families in batches. A played or installed game does not prove purchase or ongoing Game Pass access.

The host uses getInstalledGames and Titles.h to match local packages using product ID, package family or title ID. Ambiguous matches are ignored. The install/client operations return the Xbox product page URI for the host to open after confirmation. The Xbox app checks access and controls downloads. GameBOX observes package registration and can launch the game after installation. Launch uses a registered Windows app entry. Manage returns the package-specific Windows settings URI. The plugin never removes or modifies game files.
