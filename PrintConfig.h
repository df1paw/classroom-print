/*
 * PrintConfig.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Classroom Print settings.
 *
 * Computer settings (student side and defaults) live in the Veyon configuration below the key
 * group "ClassroomPrint" (Windows: HKLM\SOFTWARE\Veyon Solutions\Veyon), edited on the
 * "Classroom Print" page of the Veyon Configurator, like Classroom Guard. Only Veyon's generic
 * value()/setValue() are used.
 *
 * What the teacher changes in the print window (printer, copies, duplex ...) is stored per
 * Windows user (HKCU\Software\ClassroomPrint\Master); the Veyon configuration then only gives
 * the defaults.
 */

#pragma once

#include <QString>
#include <QVariant>

namespace PrintConfig
{

enum PrinterModes { PrinterAutomatic = 0, PrinterAlways = 1, PrinterNever = 2 };

namespace Key
{
// student computer. Automatic = the printer is set up on every computer that runs the Veyon
// Server but has no Veyon Master installed (copying the DLL is all that is needed).
constexpr const char* PrinterMode = "PrinterMode";             // 0 automatic (default), 1 always, 2 never
constexpr const char* RetentionHours = "RetentionHours";       // keep jobs this long (24)
constexpr const char* MaxJobMegabytes = "MaxJobMegabytes";     // refuse larger jobs (256)
constexpr const char* ShowStudentNotice = "ShowStudentNotice"; // notices on the student desktop (true)
constexpr const char* NoticeSeconds = "NoticeSeconds";         // (6)
// teacher computer (defaults)
constexpr const char* TargetPrinter = "TargetPrinter";         // "" = default printer of the teacher
constexpr const char* Copies = "Copies";
constexpr const char* Duplex = "Duplex";
constexpr const char* Monochrome = "Monochrome";
constexpr const char* AutoRelease = "AutoRelease";             // print new jobs at once (false)
constexpr const char* SoundOnNewJob = "SoundOnNewJob";         // (true)
constexpr const char* PollSeconds = "PollSeconds";             // (3)
constexpr const char* HistoryEnabled = "HistoryEnabled";       // write history.csv (true)
constexpr const char* HistoryWithNames = "HistoryWithNames";   // names of students in it (true)
}

bool getBool(const char* key, bool defaultValue);
int getInt(const char* key, int defaultValue);
QString getString(const char* key, const QString& defaultValue = QString());
void setBool(const char* key, bool value);
void setInt(const char* key, int value);
void setString(const char* key, const QString& value);

// Per-user settings of the print window: value, falling back to the Veyon configuration default.
QVariant userValue(const char* key, const QVariant& defaultValue);
void setUserValue(const char* key, const QVariant& value);

} // namespace PrintConfig
