/*
 * PrintAboutDialog.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * "About" window: version, copyright, licence and the licences of the software that is
 * delivered with the plugin. Used by the Master window and the Configurator page.
 */

#pragma once

#include <QDialog>

class PrintAboutDialog : public QDialog
{
	Q_OBJECT
public:
	explicit PrintAboutDialog(QWidget* parent = nullptr);

private:
	void openPdfiumLicences();
};
