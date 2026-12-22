<div align="center">

# 🌙 LUNAR EXTERNAL CHESS ASSIST

### See the next move before moonlight.

**A native Windows chess analysis overlay — Made by Sutanu.**

<p>
  <img src="https://img.shields.io/badge/platform-Windows-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/language-C%2B%2B17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++17" />
  <img src="https://img.shields.io/badge/graphics-Direct3D%2011-0078D4?style=for-the-badge" alt="Direct3D 11" />
  <img src="https://img.shields.io/badge/interface-Dear%20ImGui-8A5CF6?style=for-the-badge" alt="Dear ImGui" />
  <img src="https://img.shields.io/badge/build-CMake-064F8C?style=for-the-badge&logo=cmake&logoColor=white" alt="CMake" />
</p>

*A configurable external chessboard overlay with engine analysis, board recognition, rich visual tools and optional interaction controls.*

</div>

---

## 📑 Contents

- [Overview](#-overview)
- [Features at a Glance](#-features-at-a-glance)
- [Design Principles](#-design-principles)
- [Screen Capture & Board Recognition](#️-screen-capture--board-recognition)
- [UCI Engine System](#-uci-engine-system)
- [Overlay & Visual Customization](#-overlay--visual-customization)
- [Position Analysis & Tactics](#-position-analysis--tactics)
- [PGN Review & Puzzle Tools](#-pgn-review--puzzle-tools)
- [Interaction & Humanization Controls](#-interaction--humanization-controls)
- [Streamer Mode & Privacy](#-streamer-mode--privacy)
- [FEN Bridge Integration](#-fen-bridge-integration)
- [Recommended Engine Package](#-recommended-engine-package)
- [Default Hotkeys](#-default-hotkeys)
- [Project Layout](#-project-layout)
- [Build from Source](#️-build-from-source)
- [Tutorial & Setup Video](#-tutorial--setup-video)
- [Configuration & Troubleshooting](#-configuration--troubleshooting)
- [Responsible Use](#-responsible-use)
- [Credits & Links](#-credits--links)

---

## 📖 Overview

**Lunar External Chess Assist (LECA)** is a Windows desktop chess analysis overlay built with **C++17, Direct3D 11 and Dear ImGui**. It brings board capture, piece recognition, UCI engine analysis and a highly configurable visual layer together in one native application.

The application is designed around a modular workflow: capture a board, recognize its position, pass the resulting position to a selected UCI engine, and display analysis through an overlay that can be adjusted to suit the user's setup.

The project includes support for external engine executables, engine-specific profiles, configurable arrows, evaluation displays, tactical annotations, PGN review tools and an optional interaction layer.

> **Safe defaults:** capture, analysis, autoplay and Streamer Mode are disabled at launch. Each feature must be enabled intentionally from the application.

---

## ✨ Features at a Glance

| | Area | Highlights |
|:-:|---|---|
| 🖥️ | **Capture** | Windows Graphics Capture or DXGI Desktop Duplication |
| ♟️ | **Recognition** | Template-based piece recognition and calibration wizard |
| 🧠 | **Engines** | UCI engine discovery, profiles and configurable options |
| 🔌 | **Compatibility** | Stockfish, Patricia, Lc0/Maia and Komodo/Dragon engine families |
| 🏹 | **Overlay** | Multiple arrow sets, styles, colors, heads and evaluation labels |
| 📊 | **Evaluation** | Evaluation bar, principal variation HUD and position information |
| ♜ | **Tactics** | Hanging pieces, forks, pins, skewers and discovered attacks |
| 📚 | **Review** | PGN review, move classifications, evaluation graph and puzzle mode |
| 🎛️ | **Profiles** | Saved settings, engine profiles and calibrated piece-set profiles |
| 🎥 | **Privacy** | Optional Windows capture exclusion through Streamer Mode |
| ⚙️ | **Controls** | Rebindable hotkeys and configurable interaction settings |
| 🔗 | **Extensions** | Separate FEN Bridge and curated external engine package |

---

## 🧩 Design Principles

### Native Windows application

LECA is built as a native Windows desktop program using C++17, Direct3D 11 and Dear ImGui. The project is intended to run as a standalone executable, with supporting folders placed alongside the application.

### Modular engine support

The engine layer uses the Universal Chess Interface (UCI) so compatible engines can be discovered and configured without tying the application to one engine implementation.

### Configurable by default

Visual preferences, hotkeys, engine profiles and application settings are intended to be managed from the UI and persisted in the local configuration file.

### Explicit feature activation

Capture, analysis and interaction features start disabled. This gives the user control over when the application reads the screen or begins processing a position.

---

## 🖥️ Screen Capture & Board Recognition

LECA supports two Windows desktop-capture backends:

| Capture backend | Description |
|---|---|
| **Windows Graphics Capture** | Default capture path for supported Windows environments |
| **DXGI Desktop Duplication** | Alternative desktop capture backend |

### Capture controls

- Configurable capture rate from **1 to 30 FPS**.
- Change debounce to reduce unnecessary board updates when the screen is static or transitioning.
- Capture and analysis can be enabled or disabled independently.
- Capture starts disabled and requires an explicit user action.

### Piece recognition

The recognition system uses template matching to identify chess pieces from the captured board.

- Template-based piece recognition.
- Starting-position calibration wizard.
- Saved calibration profiles for different piece sets.
- Separate `piece_sets/` directory for profile files.

**Calibration matters:** board scale, piece artwork, board theme and capture quality can affect recognition. Re-run calibration when the board appearance or display scale changes.

---

## 🧠 UCI Engine System

LECA discovers UCI-compatible engines placed in the local `engines/` directory. This keeps the application flexible and lets users choose the engine and configuration that suit their hardware and analysis needs.

### Engine families

| Engine | Integration notes |
|---|---|
| **Stockfish** | UCI engine support; project target noted as Stockfish 19 |
| **Patricia** | UCI engine support; project notes reference Patricia 5.1 |
| **Lc0 / Leela Chess Zero** | Supports Lc0 with compatible network weights |
| **Maia** | Maia networks can be used through the supported Lc0 workflow; Maia 3 is distributed separately by its project |
| **Komodo / Dragon** | UCI engine support for compatible Komodo or Dragon builds |

Engine names and versions above describe the project's intended compatibility targets. Availability, licensing and exact UCI options depend on the engine build you install.

### Engine features

- Automatic scan of the `engines/` folder.
- UCI protocol integration.
- Dynamic UCI option inspector for engine-specific settings.
- Per-engine profiles so supported options can be configured separately.
- Polyglot `.bin` opening-book support.
- Engine comparison mode.
- Automatic engine restart after an unexpected process exit.

### Install an engine

1. Download a UCI-compatible engine from its official project or another trusted distributor.
2. Place the engine executable in the `engines/` directory beside `LunarExternalChessAssist.exe`.
3. Add any required network or weight files in the location expected by that engine.
4. Start LECA and open the engine selector or engine settings.
5. Select the engine and review its available UCI options.

Some engines require additional network files, runtimes or hardware-specific builds. Follow the selected engine's own installation and licensing instructions.

---

## 🏹 Overlay & Visual Customization

The overlay is designed to make analysis information readable without forcing a single visual style.

### Move arrows

- Display **1 to 8 configurable arrows**.
- Solid, dashed and tapered arrow styles.
- Triangle, chevron and open arrowheads.
- Curved paths for knight jumps.
- Color modes based on rank, evaluation or selected engine.
- Evaluation labels at arrow tips.
- Separate visual indicators for candidate moves, premoves and threats.
- Multiple arrow sets that can be switched with hotkeys.

### Board information

- Evaluation bar.
- Principal variation (PV) heads-up display.
- Board coordinates.
- Configurable arrow visibility and visual styling.
- Optional threat and premove indicators.

### Visual tuning

The overlay is intended to provide control over arrow count, appearance, color, labels and displayed analysis elements. The goal is to keep the board legible while allowing the user to choose how much information is shown.

---

## 📊 Position Analysis & Tactics

LECA brings several common chess-analysis annotations into the overlay.

### Tactical indicators

- Hanging-piece identification.
- Fork detection.
- Pin detection.
- Skewer detection.
- Discovered-attack detection.
- Pawn-structure information.
- King-safety information.

### Engine analysis display

- Engine evaluation information.
- Principal variation display.
- Candidate-move arrows.
- Move and threat annotations.
- Comparison mode for supported engines.

Tactical annotations are analysis aids, not a substitute for checking the complete position. Recognition errors or unusual positions can affect the displayed result.

---

## 📚 PGN Review & Puzzle Tools

The project also includes tools for reviewing recorded games and studying positions away from live play.

- PGN review workflow.
- Move classification and accuracy information.
- Evaluation graph across the game.
- Puzzle mode for working through chess positions.
- Tactical annotations to help inspect critical moments.

Review results depend on the PGN data and the analysis settings used. Treat generated classifications and accuracy figures as estimates rather than official ratings.

---

## 🎛️ Profiles & Configuration

LECA stores application settings locally so common preferences can be retained between sessions.

| Location | Purpose |
|---|---|
| `lca_config.json` | Main application settings, profiles and hotkeys |
| `piece_sets/` | Saved board and piece calibration profiles |
| `engines/` | External UCI engine executables and related files |
| `logs/` | Rotating application log files |

Configuration includes the settings and profiles supported by the application, including hotkeys, engine preferences and visual options.

**Tip:** keep a backup of `lca_config.json` and your calibration profiles before making large configuration changes.

---

## 🖱️ Interaction & Humanization Controls

The application specification includes an optional interaction layer with configurable mouse movement and timing behavior.

The described controls include:

- Optional mouse interaction.
- Smooth movement paths.
- Configurable movement variation.
- Adjustable reaction-delay behavior.
- Immediate interruption when a physical keyboard key is pressed.
- Autoplay disabled by default and controlled separately from analysis.

These controls are optional. They should only be used in environments where automated input is permitted. They are not a guarantee of compatibility with any chess platform, and this project does not claim to make automated play undetectable.

---

## 🎥 Streamer Mode & Privacy

LECA includes an optional **Streamer Mode** based on the Windows `WDA_EXCLUDEFROMCAPTURE` display-affinity feature.

- Streamer Mode is off by default.
- It can be toggled from the application or its assigned hotkey.
- It requests exclusion of the relevant window from supported capture paths.

Capture exclusion is platform- and software-dependent. It is not a security boundary and should not be treated as a guarantee that the window will be hidden from every recording, screenshot or remote-display application.

---

## 🔗 External Integrations

LECA is designed to work alongside separate companion projects. These components are maintained in their own repositories.

### 🌉 Lunar External FEN Bridge

**Repository:** [RealSutanu/Lunar-External-FEN-Bridge](https://github.com/RealSutanu/Lunar-External-FEN-Bridge)

The FEN Bridge is a separate companion project for the external FEN workflow. Visit its repository for its own setup instructions, supported integration details and updates.

### 🧠 Lunar Assist External Engines

**Repository:** [RealSutanu/Lunar-Assist-External-Engines](https://github.com/RealSutanu/Lunar-Assist-External-Engines)

A separate collection of recommended and tuned external engines intended for use with the Lunar Assist project family. Check the repository documentation for engine-specific files, setup guidance and compatibility notes.

> Companion repositories are separate downloads. Their contents are not necessarily bundled with the main application.

---

## ⌨️ Default Hotkeys

All listed hotkeys are intended to be rebindable from the Config tab.

| Hotkey | Action |
|---|---|
| `F8` | Toggle click-through / overlay lock |
| `F9` | Toggle overlay visibility |
| `F6` | Toggle analysis on or off |
| `F7` | Toggle autoplay on or off; physical keyboard input also stops it |
| `F10` | Toggle Streamer Mode |
| `Ctrl + Alt + E` | Cycle engine |
| `Ctrl + ]` | Next arrow set |
| `Ctrl + [` | Previous arrow set |
| `Ctrl + Space` | Reveal puzzle arrows |
| `Ctrl + Alt + End` | Exit application |

If a hotkey conflicts with another application or Windows shortcut, change it in the configuration interface.

---

## 📁 Project Layout

The expected runtime layout is:

```text
LunarExternalChessAssist/
│
├── LunarExternalChessAssist.exe
├── engines/                  # UCI engine executables and required engine files
├── piece_sets/               # Saved piece-recognition calibration profiles
├── logs/                     # Rotating application logs
└── lca_config.json            # Settings, profiles and hotkeys
```

The exact contents may vary by release and build configuration. Keep the supporting folders beside the executable unless the application settings specify another location.

---

## 🛠️ Build from Source

### Requirements

- Windows development environment.
- Visual Studio 2022 with the C++ desktop development workload.
- CMake.
- Windows SDK with Direct3D 11 headers and libraries.
- Project dependencies as provided or documented in the source repository.

### Configure and build

Open a **Developer PowerShell for Visual Studio 2022** in the project root and run:

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The expected output path is:

```text
build/Release/LunarExternalChessAssist.exe
```

If your source tree uses a different executable target name, use the target and output name defined by the project's CMake configuration.

### Run

1. Build the `Release` configuration.
2. Place the required runtime folders beside the generated executable.
3. Add your selected UCI engines to `engines/`.
4. Launch the application.
5. Complete board calibration before enabling recognition.
6. Enable capture and analysis only when you are ready to use them.

---

## 🎬 Tutorial & Setup Video



https://github.com/user-attachments/assets/d57b069a-1c95-4ef6-8713-2bd193d13904



---

## 🧰 Troubleshooting

| Issue | Things to check |
|---|---|
| No engine appears | Confirm the engine executable is inside `engines/` and supports UCI. |
| Engine fails to start | Check the engine's required files, runtime dependencies, permissions and log output. |
| Piece recognition is inaccurate | Re-run calibration and confirm board scale, theme and piece set have not changed. |
| Board updates are delayed | Review capture backend, capture FPS and change-debounce settings. |
| Overlay is not visible | Check overlay visibility, click-through lock and display scaling. |
| Streamer Mode does not hide the window | Confirm the capture software supports the Windows exclusion request; behavior is not universal. |
| Hotkey does not respond | Check for conflicts and rebind it from the Config tab. |

For a useful bug report, include the application log, Windows version, capture backend, selected engine and the steps needed to reproduce the issue. Do not include private account information or credentials.

---

## ⚖️ Responsible Use

Lunar External Chess Assist is a chess analysis and overlay project. Chess websites, tournaments and competitions may restrict or prohibit engine assistance, overlays and automated input during games.

- Follow the rules of the website, event or competition you are participating in.
- Use engine analysis, PGN review and puzzle tools for study or in environments where assistance is explicitly allowed.
- Do not use automated input or engine assistance to gain an unfair advantage in rated, competitive or tournament games.
- Respect the licenses and distribution terms of every third-party engine and network file you install.
- Keep capture, analysis and interaction features disabled when they are not needed.

The user is responsible for ensuring that their use of the application complies with applicable platform rules and event regulations.

---

## 🔗 Links & Credits

| Resource | Link |
|---|---|
| **Lunar External FEN Bridge** | [GitHub Repository](https://github.com/RealSutanu/Lunar-External-FEN-Bridge) |
| **Lunar Assist External Engines** | [GitHub Repository](https://github.com/RealSutanu/Lunar-Assist-External-Engines) |
| **Lunar External Chess Assist** | [Main Repository](https://github.com/RealSutanu/Lunar-External-Chess-Assist) |
| **Stockfish** | [Official Website](https://stockfishchess.org/) · [GitHub](https://github.com/official-stockfish/Stockfish) |
| **Patricia** | [GitHub](https://github.com/Adam-Kulju/Patricia) |
| **Leela Chess Zero** | [Website](https://lczero.org/) · [GitHub](https://github.com/LeelaChessZero/lc0) |
| **Maia Chess** | [GitHub](https://github.com/CSSLab/maia-chess) |
| **Komodo Chess** | [Official Website](https://komodochess.com/) |

Third-party engine projects are independent of Lunar External Chess Assist. Their names and trademarks belong to their respective owners.

---

<div align="center">

**🌙 LUNAR EXTERNAL CHESS ASSIST**

*See the next move before moonlight.*

**Made by Sutanu**

</div>
