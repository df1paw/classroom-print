# Changelog

## 1.0.0 (unreleased)

First version.

- Virtual printer "Klassenzimmer-Druck" on the student computers (driver "Microsoft Print To PDF"
  on a file port); print jobs are held as PDF until the teacher decides.
- Veyon Master: print window with job list, preview (PDFium), printer selection, copies, duplex,
  black and white, page range, print / discard, print automatically, history (also as CSV).
- Optional: make the virtual printer the default printer of the students and keep it that way.
- Notices for the students (sent / printed / discarded), German texts.
- Installation by copying the DLL: PDFium is contained in the plugin; the printer is set up
  automatically on computers without Veyon Master.
- Configurator page with settings, test buttons and log.
- Info window with version, licence and third-party software.
- Supported: Windows 64-bit, Veyon 4.9 or newer (Qt 6). Not supported: 32-bit Windows, Veyon before 4.9.
- GitHub workflow builds both DLL variants and checks them against the real Veyon files; a version tag
  creates a draft release.
