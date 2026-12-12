# Classroom Print - Kurzanleitung für Lehrkräfte

**Was ist das?** Schüler drucken auf den Drucker **"Klassenzimmer-Druck"**. Der Auftrag wird nicht
gedruckt, sondern landet bei Ihnen. Sie sehen eine Vorschau und entscheiden: drucken oder verwerfen.

## Ablauf

1. Veyon Master öffnen, in der Leiste **Druckaufträge > Druckaufträge anzeigen** wählen.
   Das Fenster kann im Hintergrund bleiben; bei einem neuen Auftrag blinkt es in der Taskleiste.
2. Auftrag in der Liste anklicken: rechts erscheint die Vorschau (Seiten mit den Pfeilen blättern).
3. **Drucken** (Enter) oder **Verwerfen** (Entf). Mehrere Aufträge lassen sich mit Strg/Umschalt markieren.
4. Der Schüler bekommt eine kurze Meldung ("gedruckt" oder "nicht gedruckt").

## Einstellungen im Fenster

* **Drucker, Kopien, Duplex, Schwarzweiß** - gelten für alle folgenden Drucke und werden gemerkt.
* **Zu druckende Seiten** - z. B. `1-3,5`; leer = alle (nur bei einem gewählten Auftrag).
* **Automatisch drucken** - neue Aufträge gehen ohne Prüfung sofort an den Drucker
  (z. B. wenn alle ein Ergebnis abgeben).
* **Standarddrucker erzwingen** - der virtuelle Drucker wird bei den Schülern zum Standarddrucker
  und bleibt es, auch wenn sie ihn ändern. Mit **Druckaufträge > Standarddrucker freigeben**
  (oder erneutem Klick) endet das; der vorherige Standarddrucker kommt zurück.
* **Info...** (unten rechts im Fenster) - Version, Lizenz und Fremdsoftware.
* **Verlauf** (zweiter Reiter) - was wurde gedruckt oder verworfen. Zusätzlich als `history.csv`.

## Wenn etwas nicht geht

* **Keine Vorschau** (Meldung zu pdfium): **Im PDF-Programm öffnen** nutzen und `C:\Users\<Name>\AppData\Local\ClassroomPrint`
  prüfen (dort legt das Plugin die PDF-Bibliothek ab).
* **Es kommen keine Aufträge**: Wurde auf dem Schüler-PC die DLL kopiert und der Veyon-Dienst neu gestartet? Auf Computern mit Veyon Master wird der Drucker absichtlich nicht eingerichtet. Protokoll:
  `C:\ProgramData\ClassroomPrint\classroom-print.log` auf dem Schüler-PC.
* Ohne Auswahl in Veyon gelten alle Computer des Raums.

**Datenschutz:** Sie sehen die Dokumente der Schüler. Bitte weisen Sie die Schüler darauf hin.
