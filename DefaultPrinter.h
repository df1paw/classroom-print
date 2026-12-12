/*
 * DefaultPrinter.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Worker side (runs in the student's session): makes the virtual printer the default printer of
 * the logged-in user and brings it back whenever the student changes it. Plain Win32, no Qt.
 */

#pragma once

#include <string>

namespace DefaultPrinter
{

// enable = true : if the default printer is a different one, remember it and switch to `name`
//                 (also turns off "Let Windows manage my default printer").
// enable = false: restore the remembered default printer, if there is one.
// Returns false if the printer cannot be made the default (e.g. it is not installed).
bool apply(bool enable, const std::wstring& name);

} // namespace DefaultPrinter
