/*
 * PrintTranslator.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * German texts of Classroom Print. The source texts in the code are English; this table
 * replaces them when the system language is German (no .ts/.qm files needed in a plugin).
 */

#pragma once

namespace PrintTranslator
{

bool isGerman();

// Installs the German translator once, if the system language is German.
void installIfGerman();

} // namespace PrintTranslator
