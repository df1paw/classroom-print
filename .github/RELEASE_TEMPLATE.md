# Classroom Print @VERSION@

Virtual printer for the student computers: students print, the teacher previews the document in
the Veyon Master and sends it to a real printer or discards it.
Virtueller Drucker für die Schüler-PCs: Schüler drucken, die Lehrkraft prüft die Vorschau im Veyon
Master und sendet an einen echten Drucker oder verwirft.

## Which file? / Welche Datei?

| Veyon | File / Datei |
|-------|--------------|
| 4.11.x | `classroom-print-qt6-v411.dll` |
| 4.9.x and 4.10.x | `classroom-print-qt6.dll` |

Windows 64-bit only (Veyon 4.9 or newer, Qt 6). 32-bit Windows and Veyon before 4.9 are not supported.
Nur Windows 64 Bit (Veyon 4.9 oder neuer, Qt 6). 32 Bit und Veyon vor 4.9 werden nicht unterstützt.

@NOTE@
## Install / Installation

1. Copy **one** matching DLL to `C:\Program Files\Veyon\plugins\` on **every** computer (students and
   teacher); remove older `classroom-print-*.dll` there.
   **Eine** passende DLL auf **jedem** Computer (Schüler und Lehrer) nach `C:\Program Files\Veyon\plugins\`
   kopieren; ältere `classroom-print-*.dll` dort löschen.
2. Restart Veyon: the service on the students (`Restart-Service VeyonService`), the Master on the teacher.
   Veyon neu starten: den Dienst bei den Schülern, den Master beim Lehrer.
3. Nothing else is needed: the printer "Klassenzimmer-Druck" is set up automatically on computers without
   Veyon Master. / Mehr ist nicht nötig: der Drucker "Klassenzimmer-Druck" wird auf Computern ohne
   Veyon Master automatisch eingerichtet.

Try it on one computer first. Details: [README](../../blob/main/README.md),
[README.de](../../blob/main/README.de.md).
Bitte zuerst an einem Computer ausprobieren.

## Changes / Änderungen

@CHANGELOG@

## SHA-256

```
@SHA256@
```

`print_capture_cli.exe` is a test program for the student side (no Veyon needed).
`THIRD-PARTY-LICENSES.txt` holds the licences of PDFium and its components.
License: GPL-2.0-or-later.
