/*
 * PrintCapture.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Classroom Print: virtual printer on a student computer.
 *
 * The printer uses Windows' built-in driver "Microsoft Print To PDF" on a local port whose
 * name is a file (%ProgramData%\ClassroomPrint\spool\print.pdf). The spooler opens that file for
 * the duration of one job and writes the finished PDF into it. While the spooler holds the file
 * it cannot be renamed; we try to move it away, and the first rename that works means "the PDF is
 * complete". The next job then creates a fresh file. (A named-pipe port was tried first, but the
 * spooler hangs on it with Microsoft Print To PDF.)
 *
 * Every job is stored as <id>.pdf + <id>.json (user, document name, pages, size) in the
 * store directory until the Master has fetched it, or until it is too old.
 *
 * Pure Win32 + C++ standard library (no Qt), so it can be tested without Veyon.
 */

#pragma once

#include <functional>
#include <string>

namespace PrintCapture
{

// Printer name as the student sees it.
extern const wchar_t* const PrinterName;

// %ProgramData%\ClassroomPrint\jobs
std::wstring defaultStoreDirectory();

// Creates port and printer (idempotent). Needs administrator/SYSTEM rights.
bool installPrinter(std::wstring& error);
// Removes printer and port. Jobs already stored are kept.
bool removePrinter(std::wstring& error);

// Starts the background thread that receives jobs. Safe to call twice.
bool start(const std::wstring& storeDirectory);
// Stops the thread (a job that is just being received is finished first).
void stop();
bool isRunning();

// Appends a line to %ProgramData%\ClassroomPrint\classroom-print.log
void log(const std::wstring& text);

// Retention and size limit (defaults: 24 hours, 256 MB). Jobs older than the retention are
// deleted when a new job arrives; larger jobs are cut off and not stored.
void setLimits(int maxAgeHours, unsigned long long maxJobBytes);

// Called (from the capture thread) after a job has been stored completely.
void setJobCallback(std::function<void(const std::wstring& document, unsigned pages)> callback);

} // namespace PrintCapture
