<div align="center">

# Classroom Print

**Ein virtueller Drucker für die Schüler-PCs, gesteuert vom Veyon Master:**
Schüler drucken, die Lehrkraft sieht eine Vorschau und sendet das Dokument an einen echten Drucker oder verwirft es.

[![License: GPL v2+](https://img.shields.io/badge/license-GPL--2.0--or--later-blue.svg)](LICENSE)
![Platform: Windows](https://img.shields.io/badge/platform-Windows-0078D6.svg)
![Veyon 4.9+](https://img.shields.io/badge/Veyon-4.9%20%E2%80%93%204.11-green.svg)

English description: [README.md](README.md)

</div>

Alles, was ein Schüler druckt, wird als PDF zurückgehalten. Die Lehrkraft prüft es im Veyon Master
und sendet es an einen echten Drucker oder verwirft es. Auf Wunsch macht die Lehrkraft den
virtuellen Drucker zum Standarddrucker der Schüler. Plugin eines Drittanbieters, nicht Teil von
Veyon. **Nur Windows 64 Bit, Veyon 4.9 oder neuer (Qt 6).** 32-Bit-Windows und Veyon vor 4.9 (Qt 5) werden nicht unterstützt.

## So funktioniert es

* **Kein eigener Druckertreiber.** Der Drucker verwendet den Treiber, den Windows mitbringt
  ("Microsoft Print To PDF"), an einem lokalen Port, der eine Datei ist. Sobald der Spooler die
  Datei fertig geschrieben hat, nimmt das Plugin sie weg und speichert sie als Auftrag mit
  Benutzer und Dokumentname.
* **Vorschau und Druck** über PDFium (`pdfium.dll` steckt im Plugin, nur am Lehrer-PC im Einsatz).
  Die Seiten werden direkt in den Druckerkontext gezeichnet, Text bleibt also Vektorgrafik.
* **Meldungen für Schüler** (gesendet / gedruckt / verworfen) erscheinen in der Ecke des Bildschirms.
* **Standarddrucker erzwingen:** Der Worker setzt den virtuellen Drucker als Standard und stellt
  ihn binnen 3 Sekunden wieder ein, wenn der Schüler ihn ändert. Der Dienst erneuert den Auftrag
  alle 10 Sekunden (übersteht eine Abmeldung). Er endet mit "Standarddrucker freigeben"
  (der frühere Standarddrucker kommt zurück) oder einem Neustart des Veyon-Servers.
* **Verlauf** der Sitzung im Fenster und als `history.csv`, mit oder ohne Namen.
* **Info-Fenster** (Schaltfläche *Info...* im Druckfenster und auf der Konfigurator-Seite):
  Version, Lizenz und Fremdsoftware.

## Installation

1. Bauen: `.\tools\build-windows.ps1` (Veyon, Qt 6 MinGW und CMake installiert). Ergebnis in `dist\`:
   `classroom-print-qt6-v411.dll`. Oder die DLL aus den [Releases](../../releases) nehmen: `classroom-print-qt6-v411.dll` für Veyon 4.11,
   `classroom-print-qt6.dll` für Veyon 4.9 und 4.10.
2. **DLL nach `C:\Program Files\Veyon\plugins\` kopieren, auf jedem Computer** (Schüler und Lehrer),
   und Veyon neu starten: den Dienst bei den Schülern (`Restart-Service VeyonService`), den Master
   beim Lehrer. Mehr ist nicht nötig:
   * `pdfium.dll` steckt in der Plugin-DLL; der Master legt sie beim ersten Öffnen des
     Druckfensters nach `%LOCALAPPDATA%\ClassroomPrint`.
   * Der virtuelle Drucker wird automatisch auf jedem Computer eingerichtet, auf dem der
     Veyon-Server läuft und kein Veyon Master installiert ist. Umschalten im Konfigurator
     (*Classroom Print*: automatisch / immer / nie) oder mit
     `reg add HKLM\SOFTWARE\ClassroomPrint /v Enabled /t REG_DWORD /d 1 /f` (`0` = aus). Auf einem
     Computer, der Lehrer- und Schüler-PC zugleich ist (Testaufbau), braucht man den Wert `1`.
   * Alle weiteren Einstellungen haben brauchbare Vorgaben (24 h Aufbewahrung, Meldungen an, ...).

Alle DLL-Varianten baut und prüft der GitHub-Workflow (`.github/workflows/build.yml`) gegen das
echt installierte Veyon; ein Versions-Tag legt einen Release-Entwurf an, siehe
[docs/VEROEFFENTLICHEN.md](docs/VEROEFFENTLICHEN.md).

Entfernen: DLL löschen, Veyon neu starten und den Drucker entfernen (Konfigurator-Seite >
*Drucker entfernen*).

Eine Kurzanleitung für Lehrkräfte steht in [docs/KURZANLEITUNG.md](docs/KURZANLEITUNG.md), ein
Testablauf in [docs/TESTABLAUF-LOKAL.md](docs/TESTABLAUF-LOKAL.md).

## Datenschutz

Die Lehrkraft sieht die Dokumente der Schüler: bitte die Schüler darauf hinweisen. Aufträge liegen
auf dem Schüler-PC nur für SYSTEM und Administratoren lesbar, werden nach dem Drucken/Verwerfen
und nach der Aufbewahrungszeit gelöscht. Der Spool-Ordner erlaubt Benutzern nur das Anlegen einer
Datei, kein Auflisten, Lesen oder Löschen; das Plugin nimmt jede Datei sofort weg. Der Verlauf
lässt sich ohne Namen führen.

## Bekannte Grenzen

- Die Meldung "Druckauftrag gesendet" erscheint beim Schüler erst, wenn sich seit dem Start des
  Veyon-Dienstes einmal ein Master verbunden hat. Der Auftrag selbst wird in jedem Fall gespeichert
  und später im Master angezeigt.
- Mehrere Aufträge in sehr kurzer Zeit verlassen sich darauf, dass das Plugin die Spool-Datei
  wegnimmt, bevor der nächste Auftrag beginnt (bisher nur mit wenigen Aufträgen getestet).
- Getestet unter Windows mit Veyon 4.11.4, Master und Schüler auf demselben Computer. Bitte
  zuerst an einem Computer ausprobieren. Der Build für Veyon 4.9/4.10 wird vom Workflow gegen die
  echten Veyon-Dateien geprüft, lief aber noch nicht in Veyon 4.9/4.10.
- Noch nicht enthalten: alle anderen Drucker der Schüler sperren; den virtuellen Drucker vom
  Master aus ein- und ausschalten.

## Lizenz

GPL-2.0-or-later, siehe [LICENSE](LICENSE). Die GPL gilt, weil das Plugin Veyons Header benutzt und
gegen `veyon-core` linkt. Das Repository enthält keinen Veyon-Code; das Build-Skript holt die
Veyon-Header der installierten Version (`git clone`) und erzeugt eine Importbibliothek aus der
installierten `veyon-core.dll`.

Fremdsoftware, siehe [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md): PDFium (BSD-3-Clause /
Apache-2.0, fertige Bibliothek von Benoit Blanchon, in `redist/` und in der Plugin-DLL), Veyon
(© Veyon Community, GPL-2.0-or-later) und Qt (LGPL-3.0). Der Druckertreiber "Microsoft Print To
PDF" gehört zu Windows und wird so verwendet, wie er installiert ist.

(c) by [Andreas Weller](https://www.andreas-weller.de/).
