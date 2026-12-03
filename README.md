# ClassPad II 2.5D City Builder (SimCity 3000 Clone)

A 2.5D isometric city-building simulator built in C with **gint** and **fxSDK** for the **Casio ClassPad II (fx-CP400 / fx-CP400+E)**. Design roads and bridges, zone Residential, Commercial, and Industrial districts, manage power and water grids, balance tax rates, and watch your city skyline grow into skyscrapers.

---

## Features
* **2.5D Isometric Engine:** True diamond-projected terrain (`32x16`) with Painter's Algorithm depth sorting, 3-shaded 3D buildings, suspension bridges over rivers, and **4-way 90° camera rotation**.
* **RCI Zoning & Auto-Growth:** Zone **RES** (Green), **COM** (Blue), and **IND** (Yellow) districts that automatically construct and upgrade through 3 density levels based on live **RCI Demand Bars**.
* **Infrastructure & Simulation:**
  * **Power Grid:** Flood-fill electricity propagation from Power Plants along roads and adjacent structures.
  * **Water Network:** Water Towers supply surrounding zones to unlock high-rise skyscrapers.
  * **Pollution, Crime & Parks:** Industrial smog lowers nearby residential land value unless buffered by Parks; Police Stations keep high-density zones safe.
* **Live Economy & News Ticker:** Dynamic tax adjustment (`1%–15%`), monthly budget ticks, and a SimCity 3000-style bottom advisor ticker.
* **Touchscreen + Keypad Controls:** Instant stylus tap-and-drag painting with zero input lag.

---

## How to Download & Install on Your ClassPad II

### Prerequisites: Install Hollyhock-3
The ClassPad II requires the **Hollyhock-3** custom firmware loader to run compiled `.hh3` add-ins:
1. Check your ClassPad II OS version (**System → System Information**).
2. Download and install **Hollyhock-3** following the official guide on [ClassPad.Dev](https://github.io).
   > **Exam Mode Note (VCE / School Exams):** Installing Hollyhock-3 modifies the calculator's firmware. If you use your ClassPad II for official school exams (such as VCE Mathematical Methods or Specialist Mathematics), restore the official Casio OS beforehand.

### Installing the Game
1. **Download the Latest Build:**
   * Go to the **Actions** tab at the top of this GitHub repository.
   * Click the latest green **Build ClassPad HH3** workflow run.
   * Scroll to the **Artifacts** section at the bottom and download **`citybuilder-hh3`**.
   * Extract the `.zip` file to get the `.hh3` binary.
2. **Transfer via USB:**
   * Connect your ClassPad II to your PC with a USB cable and select **USB Flash** on the calculator screen.
   * Copy the `.hh3` file into the **root folder** of your ClassPad drive (alongside `hollyhock.bin`).
   * Safely eject the USB drive from your computer.
3. **Launch:**
   * Open the **System** app on your ClassPad II, launch **Hollyhock-3**, and tap the city builder add-in to play.

---

## Controls

| Action | Touchscreen | Physical Keypad |
| :--- | :--- | :--- |
| **Select Tool** | Tap toolbar icons (`DEL`, `ROAD`, `RES`, `COM`, `IND`, `PWR`, `WTR`, `POL`, `PRK`) | Keys **`0`** – **`8`** |
| **Build / Zone / Bulldoze** | Tap or drag stylus across the isometric map | **`EXE`** |
| **Pan 2.5D Camera** | — | **Arrow Keys** (`↑` `↓` `←` `→`) |
| **Rotate Map 90°** | — | **`×`** (Clockwise) / **`÷`** (Counter-clockwise) |
| **Adjust Tax Rate** | — | **`+`** (Raise) / **`-`** (Lower) |
| **Quit to Hollyhock-3** | — | **`EXIT`** or **`CLEAR`** |

---

## Gameplay Tips
1. **Start with Power:** Place a **Power Plant (`PWR`)** first—electricity travels automatically through connected roads and adjacent buildings.
2. **Separate Industry from Homes:** Industrial zones (`IND`) create jobs and boost Commercial demand, but their smog prevents nearby Residential zones (`RES`) from upgrading unless you buffer them with **Parks (`PRK`)**.
3. **Add Water for Skyscrapers:** Buildings cap at Level 1 until covered by a **Water Tower (`WTR`)** radius.
4. **Build Bridges:** Select **Road (`ROAD`)** and tap directly on river water tiles to construct raised bridges.

---

## Project Structure & Building from Source
This repository builds automatically on every push using GitHub Actions and the [gint-docker](https://github.com) toolchain container (`fxsdk` + `gint`).

```text
├── .github/workflows/build.yml   # Automated cloud build compiling to .hh3
├── src/
│   ├── city.h                    # Shared map state, tile/tool enums, & prototypes
│   ├── sim.c                     # RCI demand, power/water BFS, pollution, & budget
│   ├── render.c                  # 2.5D isometric projection, rotation, & HUD
│   └── main.c                    # Hardware timer & event-draining input loop
└── README.md
```

### Manual Local Build (Linux / WSL2 / Docker)
If you have [fxSDK and gint](https://github.iowiki/gint/getting-started/introduction/) installed locally:
```bash
fxsdk new . --force
sed -i 's|src/main.c|src/main.c src/sim.c src/render.c|g' CMakeLists.txt
fxsdk build-cp
```

---

## Credits & Resources
* Built with [gint](https://planet-casio.com) & [fxSDK](https://planet-casio.com) by Lephenixnoir and the [Planète Casio](https://planet-casio.com) community.
* ClassPad II homebrew documentation and tools via [ClassPad.Dev](https://github.io).
