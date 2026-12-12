/*
 * PrintNotice.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Small notice window on the student desktop (print job sent / printed / discarded). It runs in
 * the Veyon Worker process (the user session), not in the Veyon Service.
 */

#pragma once

#include <QString>

namespace PrintNotice
{

// Shows the notice in the lower right corner of the primary screen and closes it
// after the given number of seconds (or on click). A notice that is still visible
// is replaced.
void show(const QString& text, int seconds);

} // namespace PrintNotice
