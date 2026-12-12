# Classroom Print - lokaler Testablauf (ein Windows-PC)

Ziel: Das ganze Plugin auf **einem** Rechner prüfen. Der PC ist dabei Lehrer (Veyon Master)
und Schüler (Veyon-Dienst) zugleich. Jede Stufe baut auf der vorigen auf. Bricht eine Stufe ab,
nicht weitermachen, sondern das Log schicken (siehe Ende).

Pfade: Log `C:\ProgramData\ClassroomPrint\classroom-print.log`, Aufträge `C:\ProgramData\ClassroomPrint\jobs`.
Alle Befehle in einer **Administrator**-PowerShell.

## Stufe 0 - Ausgangszustand

1. Keine alten Testprogramme: `taskkill /f /im print_capture_cli.exe`
2. Altes aufräumen: `Remove-Printer -Name "Klassenzimmer-Druck" -ErrorAction SilentlyContinue`
   und `Remove-PrinterPort -Name 'C:\ProgramData\ClassroomPrint\spool\print.pdf' -ErrorAction SilentlyContinue`
3. `Restart-Service Spooler`, dann Log löschen: `del C:\ProgramData\ClassroomPrint\classroom-print.log`

## Stufe 1 - Erfassung allein (ohne Veyon)  *entscheidet, ob der Ansatz trägt*

1. `print_capture_cli.exe install` - meldet "Drucker eingerichtet".
2. Kontrolle: `Get-Printer "Klassenzimmer-Druck" | fl Name,DriverName,PortName,PrinterStatus`
   (Treiber: Microsoft Print To PDF, Port: `C:\ProgramData\ClassroomPrint\spool\print.pdf`).
3. In **einem** Fenster `print_capture_cli.exe run` (der Veyon-Dienst muss gestoppt sein). Das Log zeigt "Print capture started".
4. Aus Word / Browser / PDF-Programm **eine** Seite auf "Klassenzimmer-Druck" drucken.
5. Erwartet: Log "The spooler started a job", "Received ... bytes", "Job stored"; in `jobs` liegt eine
   `job-....pdf`, sie lässt sich öffnen.
6. Bei Fehler direkt danach:
   `Get-WinEvent -LogName "Microsoft-Windows-PrintService/Admin" -MaxEvents 8 | fl TimeCreated,Id,Message`
7. Wiederholen mit: 5 Seiten, Querformat, zwei Aufträge schnell hintereinander, Druck aus einem zweiten Programm.
8. Enter im Fenster beendet das Programm. Läuft noch ein zweiter Empfänger, wird der Auftrag mal vom einen, mal vom anderen genommen.

**Ergebnis:** geht -> Stufe 2. Geht nicht -> Log, Admin-Ereignis und `Get-Printer`-Ausgabe schicken.

## Stufe 2 - Plugin bauen und installieren

1. Bauen: `.\tools\build-windows.ps1` -> `dist\classroom-print-qt6-v411.dll`.
2. Veyon-Dienst stoppen: `Stop-Service VeyonService`.
3. DLL nach `C:\Program Files\Veyon\plugins\` kopieren.
4. **Wichtig auf diesem PC:** Weil hier auch `veyon-master.exe` installiert ist, richtet der
   Automatikmodus den Drucker absichtlich *nicht* ein. Für den Test erzwingen:
   `New-Item HKLM:\SOFTWARE\ClassroomPrint -Force | Out-Null; New-ItemProperty HKLM:\SOFTWARE\ClassroomPrint -Name Enabled -Value 1 -PropertyType DWord -Force`
5. `Start-Service VeyonService`
6. Erwartet im Log: "Printer ... is set up", "Print capture started". Druckerliste enthält "Klassenzimmer-Druck".
7. Nicht gleichzeitig `print_capture_cli.exe run` laufen lassen (gleicher Port).

## Stufe 3 - Master verbinden

1. Veyon Master starten. Den eigenen PC als Computer hinzufügen (`localhost` bzw. Rechnername);
   Authentifizierung wie bei Guard (Schlüssel oder Anmeldung). Der Rechner muss grün/verbunden sein.
2. Leiste: **Druckaufträge** ist sichtbar.
3. Aus Word auf "Klassenzimmer-Druck" drucken.
4. **Druckaufträge > Druckaufträge anzeigen**: Auftrag erscheint innerhalb von ca. 3 s (Status wartet -> lädt -> bereit).
5. Vorschau prüfen: Seitenzahl, Blättern, Quer-/Hochformat, Schärfe.
   Beim ersten Öffnen legt das Plugin pdfium unter `%LOCALAPPDATA%\ClassroomPrint\` ab.

## Stufe 4 - Freigeben und Verwerfen

Zieldrucker für den Test: **Microsoft Print to PDF** oder **XPS Document Writer** (nicht "Klassenzimmer-Druck",
der ist in der Auswahl ausgeblendet). Dabei kommt ein Speichern-Dialog.

| Test | Erwartet |
|---|---|
| Drucken (Enter) | Auftrag verschwindet aus "Wartend", Eintrag im Verlauf, PDF wurde erzeugt |
| Verwerfen (Entf) | Auftrag weg, Verlauf "verworfen", Datei in `jobs` gelöscht |
| Seitenbereich `1-2` | nur diese Seiten im Ergebnis |
| Kopien 2, Schwarzweiß, Duplex | Einstellungen kommen am Zieldrucker an (Druckeinstellungen prüfen) |
| Mehrere Aufträge markieren, drucken | alle werden verarbeitet |
| Im PDF-Programm öffnen | PDF öffnet sich |
| Automatisch drucken an, dann neuer Auftrag | geht ohne Prüfung raus, Haken wieder aus |
| Schülermeldung | "gesendet" erscheint (siehe Stufe 5, Punkt 4) |
| Verlauf | `history.csv` unter `%LOCALAPPDATA%\ClassroomPrint` bzw. AppData des Benutzers |

## Stufe 5 - Standarddrucker erzwingen und Sonderfälle

1. Vorher einen anderen Standarddrucker einstellen. **Standarddrucker erzwingen** einschalten:
   "Klassenzimmer-Druck" wird Standard (nach höchstens ca. 10 s). Umstellen in Windows -> springt zurück.
2. Freigeben: der vorherige Standarddrucker kommt zurück.
3. Erzwingen an lassen, abmelden und wieder anmelden: nach Anmeldung wieder Standard (Erneuerung durch den Dienst).
4. **Master nie geöffnet:** Veyon-Dienst neu starten, Master geschlossen lassen, drucken. Erwartet: Auftrag landet
   in `jobs`, aber keine Schülermeldung. Master öffnen -> Auftrag erscheint (bekannte Einschränkung).
5. Master schließen, drucken, später Master öffnen: Auftrag ist noch da.
6. Dienst neu starten: Aufträge bleiben erhalten.
7. Große Datei (>50 Seiten): wird vollständig übertragen, Vorschau reagiert.
8. Datei, die kein PDF ist, wird nicht angenommen (nur Log-Eintrag).

## Stufe 6 - Aufräumen

1. Drucker und Port entfernen (Konfigurator-Seite "Classroom Print" -> Drucker entfernen, oder die Befehle aus Stufe 0).
2. `Stop-Service VeyonService`, DLL aus `C:\Program Files\Veyon\plugins\` löschen, `Start-Service VeyonService`.
3. Registry: `Remove-Item HKLM:\SOFTWARE\ClassroomPrint -Recurse`
4. Ordner `C:\ProgramData\ClassroomPrint` und `%LOCALAPPDATA%\ClassroomPrint` löschen.

## Was ich bei einem Fehler brauche

- `C:\ProgramData\ClassroomPrint\classroom-print.log`
- Ausgabe des PrintService/Admin-Befehls und von `Get-Printer` (Stufe 1, Punkt 2 und 6)
- bei Build-Fehlern: die Zeilen ab dem ersten `error`
- bei Master-Problemen: Veyon-Log (`C:\Windows\Temp\VeyonService.log`) und eine kurze Beschreibung
