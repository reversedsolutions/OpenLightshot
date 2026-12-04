<p align="center">
  <img src="assets/banner.png" alt="Reversed Solutions" width="350" />
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17%20(Win32)-3f3f46?style=for-the-badge&logo=cplusplus&logoColor=ffffff&labelColor=09090b" alt="C++17 Win32" />
  <img src="https://img.shields.io/badge/CMake-3.20%2B-52525b?style=for-the-badge&logo=cmake&logoColor=ffffff&labelColor=09090b" alt="CMake" />
  <a href="LICENSE">
    <img src="https://img.shields.io/badge/License-MIT-18181b?style=for-the-badge&labelColor=09090b" alt="MIT License" />
  </a>
</p>

<p align="center">
  <img src="assets/divider.svg" alt="" width="720" />
</p>

<p align="center">
  <img src="assets/jak.jpg" alt="jak" height="150" />
  <img src="assets/hack.jpg" alt="hack" height="150" />
  <img src="assets/deobf2.png" alt="deobf2" height="150" />
  <img src="assets/deobf.jpg" alt="deobf" height="150" />
</p>

<p align="center">
  <img src="assets/divider.svg" alt="" width="720" />
</p>

## Structure

```text
OpenLightshot/
├── source/
│   ├── common/
│   ├── launcher/
│   ├── application/
│   ├── editor/
│   ├── uploader/
│   ├── network/
│   └── capture/
├── resources/
├── third_party/
├── CMakeLists.txt
├── LICENSE
└── LEGAL.md
```

## Build

Requires Visual Studio 2022 (Desktop development with C++ x86) and CMake 3.20+.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release --parallel
```

Output binaries are placed in `build/distribution/`:
- `Lightshot.exe`
- `5.5.0.7/Lightshot.exe`
- `5.5.0.7/Lightshot.dll`
- `5.5.0.7/uploader.dll`
- `5.5.0.7/net.dll`
- `5.5.0.7/DXGIODScreenshot.dll`
- `5.5.0.7/locales/`

## Run

```powershell
.\build\distribution\Lightshot.exe
```

## License & Legal

Licensed under the [MIT License](LICENSE).

This project is an independent open-source reimplementation created for interoperability, security research, and educational study under 17 U.S.C. § 107 (Fair Use), 17 U.S.C. § 1201(f) (Interoperability), and EU Directive 2009/24/EC. Not affiliated with or endorsed by Skillbrains. See [LEGAL.md](LEGAL.md) for full legal, trademark, and takedown-resolution terms (including 17 U.S.C. § 512(f)).
