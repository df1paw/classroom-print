/*
 * PrintTranslator.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintTranslator.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>
#include <QTranslator>

namespace
{

struct Entry { const char* en; const char* de; };

const Entry kGerman[] = {
	{ "Classroom Print",
	  "Classroom Print" },
	{ "Classroom Print: virtual printer on student computers, print jobs are held for the teacher",
	  "Classroom Print: virtueller Drucker auf den Schülercomputern, Druckaufträge warten auf die Freigabe der Lehrkraft" },
	{ "Print Jobs",
	  "Druckaufträge" },
	{ "Review print jobs of the students and send them to a printer or discard them",
	  "Druckaufträge der Schüler prüfen und an einen Drucker senden oder verwerfen" },
	{ "Show Print Jobs",
	  "Druckaufträge anzeigen" },
	{ "Open the list of print jobs of the students",
	  "Liste der Druckaufträge der Schüler öffnen" },
	{ "Make Virtual Printer the Default",
	  "Virtuellen Drucker als Standard erzwingen" },
	{ "Make the virtual printer the default printer on the selected computers and keep it that way",
	  "Den virtuellen Drucker auf den ausgewählten Computern zum Standarddrucker machen und so halten" },
	{ "Release Default Printer",
	  "Standarddrucker freigeben" },
	{ "Let the students choose their default printer again on the selected computers",
	  "Die Schüler auf den ausgewählten Computern wieder selbst ihren Standarddrucker wählen lassen" },
	{ "Your print job \"%1\" was sent to your teacher.",
	  "Dein Druckauftrag \"%1\" wurde an die Lehrkraft gesendet." },
	{ "Your print job \"%1\" was printed.",
	  "Dein Druckauftrag \"%1\" wurde gedruckt." },
	{ "Your print job \"%1\" was not printed by your teacher.",
	  "Dein Druckauftrag \"%1\" wurde von der Lehrkraft nicht gedruckt." },
	{ "print job",
	  "Druckauftrag" },
	{ "Click to close",
	  "Zum Schließen klicken" },
	{ "Print jobs",
	  "Druckaufträge" },
	{ "Print jobs (%1)",
	  "Druckaufträge (%1)" },
	{ "Printer:",
	  "Drucker:" },
	{ "Copies:",
	  "Kopien:" },
	{ "Duplex",
	  "Duplex" },
	{ "Black and white",
	  "Schwarzweiß" },
	{ "Print automatically",
	  "Automatisch drucken" },
	{ "Waiting",
	  "Wartend" },
	{ "History",
	  "Verlauf" },
	{ "Time",
	  "Zeit" },
	{ "Computer",
	  "Computer" },
	{ "Student",
	  "Schüler" },
	{ "Document",
	  "Dokument" },
	{ "Pages",
	  "Seiten" },
	{ "Size",
	  "Größe" },
	{ "Status",
	  "Status" },
	{ "Result",
	  "Ergebnis" },
	{ "Printer",
	  "Drucker" },
	{ "waiting",
	  "wartet" },
	{ "loading",
	  "lädt" },
	{ "ready",
	  "bereit" },
	{ "Printed",
	  "Gedruckt" },
	{ "Discarded",
	  "Verworfen" },
	{ "Pages to print:",
	  "Zu druckende Seiten:" },
	{ "all, or e.g. 1-3,5",
	  "alle, oder z. B. 1-3,5" },
	{ "Print",
	  "Drucken" },
	{ "Discard",
	  "Verwerfen" },
	{ "Open in PDF viewer",
	  "Im PDF-Programm öffnen" },
	{ "Print the selected jobs (Enter)",
	  "Die gewählten Aufträge drucken (Enter)" },
	{ "Discard the selected jobs (Delete)",
	  "Die gewählten Aufträge verwerfen (Entf)" },
	{ "Open the selected job with the PDF viewer of this computer",
	  "Den gewählten Auftrag im PDF-Programm dieses Computers öffnen" },
	{ "No print jobs. Students print to the printer \"%1\".",
	  "Keine Druckaufträge. Die Schüler drucken auf den Drucker \"%1\"." },
	{ "Select a job to see the preview.",
	  "Auftrag wählen, um die Vorschau zu sehen." },
	{ "Loading the document ...",
	  "Dokument wird geladen ..." },
	{ "Page %1 of %2",
	  "Seite %1 von %2" },
	{ "Previous page",
	  "Vorherige Seite" },
	{ "Next page",
	  "Nächste Seite" },
	{ "The preview needs the PDF library pdfium, which could not be loaded.\n\nUse \"Open in PDF viewer\" instead.\n\n%1",
	  "Die Vorschau braucht die PDF-Bibliothek pdfium, sie konnte nicht geladen werden.\n\nNutzen Sie stattdessen \"Im PDF-Programm öffnen\".\n\n%1" },
	{ "The page selection is not valid (example: 1-3,5).",
	  "Die Seitenauswahl ist ungültig (Beispiel: 1-3,5)." },
	{ "Printing failed",
	  "Drucken fehlgeschlagen" },
	{ "The job \"%1\" could not be printed:\n\n%2",
	  "Der Auftrag \"%1\" konnte nicht gedruckt werden:\n\n%2" },
	{ "No printer is selected.",
	  "Es ist kein Drucker gewählt." },
	{ "The PDF could not be opened with the PDF viewer.",
	  "Das PDF konnte nicht im PDF-Programm geöffnet werden." },
	{ "%1 job(s) waiting, %2 selected",
	  "%1 Auftrag/Aufträge wartend, %2 gewählt" },
	{ "Default printer forced on %1 computer(s)",
	  "Standarddrucker erzwungen auf %1 Computer(n)" },
	{ "(no printer)",
	  "(kein Drucker)" },
	{ "<b>Classroom Print</b> - virtual printer on the student computers; the teacher reviews every print job and sends it to a printer or discards it",
	  "<b>Classroom Print</b> - virtueller Drucker auf den Schülercomputern; die Lehrkraft prüft jeden Druckauftrag und sendet ihn an einen Drucker oder verwirft ihn" },
	{ "Student computer (this computer, if students work here)",
	  "Schülercomputer (dieser Computer, falls hier Schüler arbeiten)" },
	{ "Set up the virtual printer \"Klassenzimmer-Druck\" on this computer",
	  "Den virtuellen Drucker \"Klassenzimmer-Druck\" auf diesem Computer einrichten" },
	{ "Keep print jobs for:",
	  "Druckaufträge aufbewahren:" },
	{ " hours",
	  " Stunden" },
	{ "Largest print job:",
	  "Größter Druckauftrag:" },
	{ " MB",
	  " MB" },
	{ "Show a notice on the student computer (job sent, printed, discarded)",
	  "Auf dem Schülercomputer eine Meldung anzeigen (Auftrag gesendet, gedruckt, verworfen)" },
	{ "Show the notice for:",
	  "Meldung anzeigen für:" },
	{ " seconds",
	  " Sekunden" },
	{ "The jobs wait on the student computer, readable only for administrators, until the teacher prints or discards them or the retention time is over. The student computer needs the Veyon Server restart to apply a change. Without any setting the printer is set up automatically on every computer that has no Veyon Master.",
	  "Die Aufträge warten auf dem Schülercomputer (nur für Administratoren lesbar), bis die Lehrkraft sie druckt oder verwirft oder die Aufbewahrungszeit abgelaufen ist. Eine Änderung wird nach einem Neustart des Veyon-Servers wirksam. Ohne Einstellung wird der Drucker automatisch auf jedem Computer eingerichtet, auf dem kein Veyon Master installiert ist." },
	{ "Teacher computer (Master): defaults",
	  "Lehrercomputer (Master): Vorgaben" },
	{ "Target printer:",
	  "Zieldrucker:" },
	{ "empty = the default printer of the teacher computer",
	  "leer = Standarddrucker des Lehrercomputers" },
	{ "Duplex (long edge)",
	  "Duplex (lange Kante)" },
	{ "Print new jobs automatically (no review)",
	  "Neue Aufträge automatisch drucken (ohne Prüfung)" },
	{ "Sound when a new job arrives",
	  "Signalton bei neuem Auftrag" },
	{ "Ask the student computers every:",
	  "Schülercomputer abfragen alle:" },
	{ "Keep a history (history.csv in the Veyon folder of the teacher's user profile)",
	  "Verlauf führen (history.csv im Benutzerprofil der Lehrkraft)" },
	{ "Names of the students in the history (otherwise only the computer name)",
	  "Namen der Schüler im Verlauf (sonst nur der Computername)" },
	{ "The teacher sees the documents of the students. Tell the students that print jobs are reviewed.",
	  "Die Lehrkraft sieht die Dokumente der Schüler. Weisen Sie die Schüler darauf hin, dass Druckaufträge geprüft werden." },
	{ "Test on this computer (administrator rights needed)",
	  "Test auf diesem Computer (Administratorrechte nötig)" },
	{ "Set up printer now",
	  "Drucker jetzt einrichten" },
	{ "Remove printer",
	  "Drucker entfernen" },
	{ "Open job folder",
	  "Auftragsordner öffnen" },
	{ "Printer set up.",
	  "Drucker eingerichtet." },
	{ "Printer removed.",
	  "Drucker entfernt." },
	{ "Failed: %1",
	  "Fehlgeschlagen: %1" },
	{ "Log",
	  "Protokoll" },
	{ "Refresh",
	  "Aktualisieren" },
	{ "Log file of this computer: %1",
	  "Protokolldatei dieses Computers: %1" },
	{ "Force default printer",
	  "Standarddrucker erzwingen" },
	{ "Make the virtual printer the default printer on all computers in the list and keep it that way (students cannot change it)",
	  "Den virtuellen Drucker auf allen Computern der Liste zum Standarddrucker machen und so halten (Schüler können ihn nicht ändern)" },
	{ "The student computer does not answer",
	  "Der Schülercomputer antwortet nicht" },
	{ "The transfer was interrupted",
	  "Die Übertragung wurde unterbrochen" },
	{ "Virtual printer \"Klassenzimmer-Druck\" on this computer:",
	  "Virtueller Drucker \"Klassenzimmer-Druck\" auf diesem Computer:" },
	{ "Automatic (on student computers, not on teacher computers)",
	  "Automatisch (auf Schülercomputern, nicht auf Lehrercomputern)" },
	{ "Always",
	  "Immer" },
	{ "Never",
	  "Nie" },
	{ "About Classroom Print",
	  "Über Classroom Print" },
	{ "Version %1",
	  "Version %1" },
	{ "A plugin for Veyon. Students print on a virtual printer; the print job is held for the teacher, who sees a preview and sends it to a real printer or discards it.",
	  "Ein Plugin für Veyon. Schüler drucken auf einen virtuellen Drucker; der Druckauftrag wartet auf die Lehrkraft, die eine Vorschau sieht und ihn an einen echten Drucker sendet oder verwirft." },
	{ "Project page",
	  "Projektseite" },
	{ "Free software, licensed under the GNU General Public License, version 2 or (at your option) any later version. See the tab \"License\".",
	  "Freie Software unter der GNU General Public License, Version 2 oder (nach Ihrer Wahl) jeder späteren Version. Siehe Reiter \"Lizenz\"." },
	{ "Privacy",
	  "Datenschutz" },
	{ "The teacher sees the documents the students print. Tell the students that print jobs are reviewed by the teacher.",
	  "Die Lehrkraft sieht die Dokumente, die Schüler drucken. Bitte weisen Sie die Schüler darauf hin, dass Druckaufträge von der Lehrkraft geprüft werden." },
	{ "Info",
	  "Info" },
	{ "Classroom Print - virtual printer plugin for Veyon\nCopyright (C) Andreas Weller - https://www.andreas-weller.de/\n\nThis program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any later version.\n\nThis program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.\n\nThe full licence text follows.",
	  "Classroom Print - Plugin für einen virtuellen Drucker in Veyon\nCopyright (C) Andreas Weller - https://www.andreas-weller.de/\n\nDieses Programm ist freie Software. Sie können es unter den Bedingungen der GNU General Public License, wie von der Free Software Foundation veröffentlicht, weitergeben und/oder modifizieren, entweder gemäß Version 2 der Lizenz oder (nach Ihrer Wahl) jeder späteren Version.\n\nDie Veröffentlichung dieses Programms erfolgt in der Hoffnung, dass es Ihnen von Nutzen sein wird, aber OHNE IRGENDEINE GARANTIE, sogar ohne die implizite Garantie der MARKTREIFE oder der VERWENDBARKEIT FÜR EINEN BESTIMMTEN ZWECK. Details finden Sie in der GNU General Public License.\n\nDer vollständige (englische) Lizenztext folgt. Rechtlich maßgeblich ist der englische Text.\n\n(Informative deutsche Übersetzung des Hinweises; verbindlich ist der englische Lizenztext.)" },
	{ "License",
	  "Lizenz" },
	{ "This plugin uses or contains the following software:",
	  "Dieses Plugin verwendet oder enthält folgende Software:" },
	{ "renders the preview and prints the documents; contained in the plugin file.",
	  "zeigt die Vorschau und druckt die Dokumente; im Plugin enthalten." },
	{ "Binary build by",
	  "Fertige Bibliothek von" },
	{ "unchanged.",
	  "unverändert." },
	{ "the plugin interface and the application the plugin runs in.",
	  "die Plugin-Schnittstelle und die Anwendung, in der das Plugin läuft." },
	{ "user interface library of Veyon, used as installed.",
	  "Oberflächenbibliothek von Veyon, so wie installiert verwendet." },
	{ "printer driver of Windows, used as installed, not redistributed.",
	  "Druckertreiber von Windows, so wie installiert verwendet, nicht mitgeliefert." },
	{ "Third-party software",
	  "Fremdsoftware" },
	{ "Open the full licence texts of PDFium",
	  "Vollständige Lizenztexte von PDFium öffnen" },
	{ "Close",
	  "Schließen" },
	{ "The licence texts could not be opened.",
	  "Die Lizenztexte konnten nicht geöffnet werden." },
	{ "About and license...",
	  "Info und Lizenz..." },
	{ "About...",
	  "Info..." },
	{ "Version, license and third-party software",
	  "Version, Lizenz und Fremdsoftware" },
};

class Translator : public QTranslator
{
public:
	explicit Translator(QObject* parent) : QTranslator(parent)
	{
		for (const Entry& e : kGerman)
			m_table.insert(QString::fromUtf8(e.en), QString::fromUtf8(e.de));
	}

	QString translate(const char* context, const char* sourceText, const char* disambiguation,
	                  int n) const override
	{
		Q_UNUSED(context)
		Q_UNUSED(disambiguation)
		Q_UNUSED(n)
		// An empty result makes Qt fall back to the source text.
		return sourceText ? m_table.value(QString::fromUtf8(sourceText)) : QString();
	}

	bool isEmpty() const override { return false; }

private:
	QHash<QString, QString> m_table;
};

} // namespace

namespace PrintTranslator
{

bool isGerman()
{
	return QLocale().language() == QLocale::German;
}

void installIfGerman()
{
	static bool done = false;
	if (done || !QCoreApplication::instance())
		return;
	done = true;
	if (isGerman())
		QCoreApplication::installTranslator(new Translator(QCoreApplication::instance()));
}

} // namespace PrintTranslator
