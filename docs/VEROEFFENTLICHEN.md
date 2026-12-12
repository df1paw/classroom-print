# Auf GitHub veröffentlichen und Releases bauen

Der Workflow `.github/workflows/build.yml` baut alle DLL-Varianten selbst. Es muss nichts lokal
gebaut werden. Unterstützt wird nur **Windows 64 Bit mit Veyon 4.9 oder neuer (Qt 6)**.

| Datei | Veyon | Qt |
|-------|-------|----|
| `classroom-print-qt6-v411.dll` | 4.11.x | 6.10 |
| `classroom-print-qt6.dll` | 4.9.x und 4.10.x | 6.7 |

Jede DLL wird nach dem Bauen gegen die echte Veyon-Version geprüft: Alle importierten Funktionen
müssen in `veyon-core.dll` und Qt vorhanden sein, die Qt-Version muss passen. Die Qt-6-DLL für
4.9/4.10 wird gegen 4.9.8 **und** 4.10.4 geprüft.

## Einmalig: Repository anlegen

1. Auf GitHub ein **leeres** Repository anlegen (ohne README, ohne Lizenz), z. B. `veyon-classroom-print`.
2. Im Projektordner:

       git init -b main
       git add .
       git commit -m "Classroom Print 1.0.0"
       git remote add origin https://github.com/<name>/veyon-classroom-print.git
       git push -u origin main

3. Reiter **Actions**: Der Workflow "Build and release" läuft. Bei grünem Haken liegen die DLLs
   unter dem Lauf bei **Artifacts**. Bei einem Fehler das Log der roten Stufe an Claude schicken.
4. Repository-Einstellungen: *About* mit Beschreibung und Topics füllen, z. B. `veyon`,
   `veyon-plugin`, `classroom`, `printing`, `virtual-printer`, `windows`, `qt`, `education`.

## Jedes Release

1. Version erhöhen: `PrintVersion.h` (`CLASSROOMPRINT_VERSION_STRING`) und in `CHANGELOG.md`
   die Überschrift `## 1.0.0 (unreleased)` zu `## 1.0.0` machen. Beides muss zum Tag passen,
   sonst bricht der Workflow ab.
2. Committen, dann den Tag setzen und hochladen:

       git commit -am "Release 1.0.0"
       git tag v1.0.0
       git push origin main v1.0.0

3. Der Workflow baut alles und legt einen **Entwurf** unter *Releases* an: alle DLLs,
   `print_capture_cli.exe`, `THIRD-PARTY-LICENSES.txt`, `SHA256SUMS.txt` und den Text
   (zweisprachig, mit Änderungen aus `CHANGELOG.md` und den Prüfsummen).
4. Den Entwurf prüfen, bei Bedarf den Text ändern und **Publish release** drücken.

## Nach der Veröffentlichung

In `PrintVersion.h` die Adresse der Projektseite in `CLASSROOMPRINT_PROJECT_URL` eintragen. Das
Info-Fenster zeigt dann den Link.

## Hinweise

- Die Download-Adresse der Veyon-Installer steht in `tools/ci-veyon.ps1`
  (`https://github.com/veyon/veyon/releases/download/v<Version>/veyon-<Version>.0-win64-setup.exe`).
  Gibt es für eine neue Veyon-Version eine andere Schreibweise, dort anpassen.
- Die Versionen, gegen die gebaut wird, stehen oben in `build.yml` (`veyon`, `extra_check`, `qt`).
  Erscheint eine neue Veyon-Version, die Zahl dort erhöhen.
- Alle Fremd-Actions sind mit einem Versions-Tag eingebunden. Wer es strenger will, ersetzt sie
  durch die Commit-Hashes.
