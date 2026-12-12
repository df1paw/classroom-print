<div align="center">

# Classroom Print

**A virtual printer for the student computers, controlled from the Veyon Master:**
students print, the teacher previews the document and sends it to a real printer or discards it.

[![License: GPL v2+](https://img.shields.io/badge/license-GPL--2.0--or--later-blue.svg)](LICENSE)
![Platform: Windows](https://img.shields.io/badge/platform-Windows-0078D6.svg)
![Veyon 4.9+](https://img.shields.io/badge/Veyon-4.9%20%E2%80%93%204.11-green.svg)

Deutsche Beschreibung: [README.de.md](README.de.md)

</div>

Everything a student prints is held as a PDF for the teacher, who previews it in the Veyon Master
and sends it to a real printer or discards it. Optionally the teacher makes the virtual printer
the students' default printer. Third-party plugin, not part of the official Veyon distribution.
**Windows 64-bit only, Veyon 4.9 or newer (Qt 6).** 32-bit Windows and Veyon before 4.9 (Qt 5) are not supported.

## How it works

```
 Student PC (Veyon Service)                         Teacher PC (Veyon Master)
 ----------------------------                       -------------------------
 printer "Klassenzimmer-Druck"                      toolbar: Print Jobs >
   driver: Microsoft Print To PDF                     Show Print Jobs
   port:   ...\ClassroomPrint\spool\print.pdf         Make Virtual Printer the Default
        |  (file closed = one finished job)           Release Default Printer
        v                                           window: list | preview | Print / Discard
 PrintCapture stores job-<id>.pdf + .json    <--- asks every 3 s (list), fetches PDF in
 in C:\ProgramData\ClassroomPrint\jobs             128 kB pieces when needed, reports result
        |
 Veyon Worker (student session): notices, default printer
```

* **No own printer driver.** The printer uses the driver Windows ships ("Microsoft Print To PDF")
  on a local port that is a file. The plugin moves the file away as soon as the spooler has
  finished writing it, and stores it as a job together with the user and document name.
* **Preview and printing** use PDFium (embedded `pdfium.dll`, only used on the teacher computer). Pages are
  drawn straight into the printer's device context, so text stays vector graphics.
* **Student notices** (sent / printed / discarded) are shown in the corner of the desktop.
* **Default printer**: the Worker sets the virtual printer as default and sets it back within
  3 seconds if the student changes it (also turns off "Let Windows manage my default printer").
  The Service renews the order every 10 s (survives a logoff). It ends with "Release Default
  Printer" (the previous default printer is restored) or a restart of the Veyon Server.
* **History** of the session in the window and as `history.csv` in the teacher's profile,
  with or without names.
* **Info window** (button *About...* in the print window and on the Configurator page): version,
  licence and third-party software.

## Install

1. Build: `.\tools\build-windows.ps1` (Veyon, Qt 6 MinGW and CMake installed).
   Result in `dist\`: `classroom-print-qt6-v411.dll` and `print_capture_cli.exe`.
   Or take the DLL from the [Releases](../../releases): `classroom-print-qt6-v411.dll` for Veyon 4.11,
   `classroom-print-qt6.dll` for Veyon 4.9 and 4.10.
2. **Copy the DLL to `C:\Program Files\Veyon\plugins\` on every computer** (students and teacher)
   and restart Veyon: the Service on the students (`Restart-Service VeyonService`), the Master on
   the teacher. That is all:
   * `pdfium.dll` is inside the plugin DLL; the Master writes it to `%LOCALAPPDATA%\ClassroomPrint`
     the first time the print window is opened.
   * The virtual printer is set up automatically on every computer that runs the Veyon Server but
     has no Veyon Master (`veyon-master.exe` next to `veyon-server.exe`). Override in the
     Configurator (*Classroom Print*: automatic / always / never) or with
     `reg add HKLM\SOFTWARE\ClassroomPrint /v Enabled /t REG_DWORD /d 1 /f` (`0` = off). On a computer that is
     both teacher and student (a test setup) the registry value `1` is needed.
   * All other settings have working defaults (24 h retention, notices on, ...).

All DLL variants are built and checked against the real Veyon by the GitHub workflow
(`.github/workflows/build.yml`); a version tag creates a draft release, see
[docs/VEROEFFENTLICHEN.md](docs/VEROEFFENTLICHEN.md) (German).

To remove: delete the DLL, restart Veyon, and remove the printer (Configurator page > *Remove printer*,
or `print_capture_cli.exe remove`).

## Test the student side without Veyon (as administrator)

    print_capture_cli.exe install     # printer + port
    print_capture_cli.exe run         # receive jobs; print from Word / browser / PDF reader
    print_capture_cli.exe remove

Expected: no dialog; a PDF + `.json` per print in `C:\ProgramData\ClassroomPrint\jobs`.
Log: `C:\ProgramData\ClassroomPrint\classroom-print.log`. Stop the Veyon Service first, or both try to
read the same port. A step-by-step test plan (German) is in [docs/TESTABLAUF-LOKAL.md](docs/TESTABLAUF-LOKAL.md).

## Settings (Veyon Configurator > Classroom Print)

Student computer: printer automatic/always/never, retention (24 h), largest job (256 MB), notices on/off and
duration. Teacher computer (defaults; the print window remembers its own choices per Windows
user): target printer, copies, duplex, black and white, print automatically, sound, poll
interval, history on/off, names in the history on/off.

## Data protection

The teacher sees the students' documents: tell the students. Jobs on the student computer are
readable only for SYSTEM and administrators, are deleted after printing/discarding and after the
retention time. The spool folder only lets users create a file, not list, read or delete; the
plugin moves each file out immediately. The history can be written without names.

## Known limits

- The notice "your print job was sent" on the student computer appears only after a Master has
  connected once since the Veyon Service started. The job itself is stored and appears in the
  Master later in any case.
- Printing is one job at a time per student computer; many jobs in a very short time rely on the
  plugin taking the spool file away before the next job starts (tested with a few jobs only).
- Tested on Windows with Veyon 4.11.4, Master and student on the same computer. Please try it
  on one computer first. The Veyon 4.9/4.10 build is checked against the real Veyon files by the build
  workflow but has not been run in Veyon 4.9/4.10 yet.
- Not included yet: blocking all other printers on the student computers; switching the virtual
  printer on and off from the Master.

## Contributing

Issues and pull requests are welcome. Please write the Veyon version, Windows version and the log
(`%ProgramData%\ClassroomPrint\classroom-print.log`) into bug reports.

## Files

| File | Role |
|------|------|
| `PrintCapture.*` | Student: printer + port file, receives and stores jobs (Win32, no Qt) |
| `PrintJobStore.*` | Student: lists / reads / deletes jobs for the Master (id checked) |
| `ClassroomPrintPlugin.*` | the plugin: features, Service / Worker / Master message handling |
| `ClassroomPrintProtocol.h` | the wire protocol |
| `PrintJobManager.*` | Master: polling, transfer, history |
| `PrintDialog.*` | Master: the window |
| `PrintAboutDialog.*`, `PrintVersion.h` | info window: version, licence, third-party software |
| `PdfRender.*`, `PrinterOutput.*` | Master: PDFium wrapper, printing (Win32, no Qt) |
| `DefaultPrinter.*` | Worker: default printer (Win32, no Qt) |
| `PrintConfig.*`, `PrintConfigurationPage.*` | settings, Configurator page |
| `PrintNotice.*`, `PrintTranslator.*` | notices, German texts |
| `redist/`, `classroom-print.rc.in` | `pdfium.dll` 159.0.8149 (x64) and its licences, embedded as Windows resource |

## License

GPL-2.0-or-later, see [LICENSE](LICENSE). The GPL applies because the plugin uses Veyon's
headers and links against `veyon-core`. The repository contains no Veyon code; the build script fetches
the Veyon headers of the installed version (`git clone`) and generates an import library from the
installed `veyon-core.dll`.

Third-party software, see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md):
[PDFium](https://pdfium.googlesource.com/pdfium/) (BSD-3-Clause / Apache-2.0, binary build by
[Benoit Blanchon](https://github.com/bblanchon/pdfium-binaries), contained in `redist/` and in the plugin DLL),
[Veyon](https://github.com/veyon/veyon) (© Veyon Community, GPL-2.0-or-later) and Qt (LGPL-3.0).
The printer driver "Microsoft Print To PDF" is part of Windows and is used as installed.

(c) by [Andreas Weller](https://www.andreas-weller.de/).
