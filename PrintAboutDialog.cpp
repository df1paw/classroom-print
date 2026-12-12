/*
 * PrintAboutDialog.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintAboutDialog.h"
#include "PrintVersion.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#include "PdfRender.h"
#endif

PrintAboutDialog::PrintAboutDialog(QWidget* parent) :
	QDialog(parent)
{
	setWindowTitle(tr("About Classroom Print"));
	resize(640, 520);

	auto* root = new QVBoxLayout(this);
	auto* tabs = new QTabWidget;
	root->addWidget(tabs, 1);

	// --- Info -----------------------------------------------------------------------------------
	{
		auto* page = new QWidget;
		auto* row = new QHBoxLayout(page);
		row->setAlignment(Qt::AlignTop);

		auto* icon = new QLabel;
		icon->setPixmap(QPixmap(QStringLiteral(":/classroom-print/print.png")).scaled(64, 64, Qt::KeepAspectRatio,
		                                                                                Qt::SmoothTransformation));
		icon->setAlignment(Qt::AlignTop);
		row->addWidget(icon);

		QString html = QStringLiteral("<h2>Classroom Print</h2><p>%1</p>")
		                   .arg(tr("Version %1").arg(QStringLiteral(CLASSROOMPRINT_VERSION_STRING)));
		html += QStringLiteral("<p>%1</p>")
		            .arg(tr("A plugin for Veyon. Students print on a virtual printer; the print job is held for the "
		                    "teacher, who sees a preview and sends it to a real printer or discards it."));
		html += QStringLiteral("<p>(c) by <a href=\"https://www.andreas-weller.de/\">Andreas Weller</a></p>");
		if (QByteArray(CLASSROOMPRINT_PROJECT_URL).size() > 0)
			html += QStringLiteral("<p>%1: <a href=\"%2\">%2</a></p>")
			            .arg(tr("Project page"), QStringLiteral(CLASSROOMPRINT_PROJECT_URL));
		html += QStringLiteral("<p>%1</p>")
		            .arg(tr("Free software, licensed under the GNU General Public License, version 2 or (at your "
		                    "option) any later version. See the tab \"License\"."));
		html += QStringLiteral("<p><b>%1</b><br>%2</p>")
		            .arg(tr("Privacy"),
		                 tr("The teacher sees the documents the students print. Tell the students that print jobs "
		                    "are reviewed by the teacher."));

		auto* text = new QLabel(html);
		text->setTextFormat(Qt::RichText);
		text->setWordWrap(true);
		text->setOpenExternalLinks(true);
		text->setTextInteractionFlags(Qt::TextBrowserInteraction);
		text->setAlignment(Qt::AlignTop);
		row->addWidget(text, 1);

		tabs->addTab(page, tr("Info"));
	}

	// --- License --------------------------------------------------------------------------------
	{
		auto* edit = new QPlainTextEdit;
		edit->setReadOnly(true);
		edit->setLineWrapMode(QPlainTextEdit::NoWrap);

		QString text = tr("Classroom Print - virtual printer plugin for Veyon\n"
		                  "Copyright (C) Andreas Weller - https://www.andreas-weller.de/\n\n"
		                  "This program is free software; you can redistribute it and/or modify it under the terms "
		                  "of the GNU General Public License as published by the Free Software Foundation; either "
		                  "version 2 of the License, or (at your option) any later version.\n\n"
		                  "This program is distributed in the hope that it will be useful, but WITHOUT ANY "
		                  "WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A "
		                  "PARTICULAR PURPOSE. See the GNU General Public License for more details.\n\n"
		                  "The full licence text follows.");
		text += QStringLiteral("\n\n------------------------------------------------------------------------\n\n");
		QFile file(QStringLiteral(":/classroom-print/LICENSE.txt"));
		if (file.open(QIODevice::ReadOnly))
			text += QString::fromUtf8(file.readAll());
		edit->setPlainText(text);
		tabs->addTab(edit, tr("License"));
	}

	// --- Third party ----------------------------------------------------------------------------
	{
		auto* page = new QWidget;
		auto* box = new QVBoxLayout(page);

		auto* browser = new QTextBrowser;
		browser->setOpenExternalLinks(true);
		browser->setHtml(
			QStringLiteral("<p>%1</p><ul>"
			               "<li><b>PDFium</b> - %2<br>BSD-3-Clause / Apache-2.0, "
			               "<a href=\"https://pdfium.googlesource.com/pdfium/\">pdfium.googlesource.com/pdfium</a>. "
			               "%3 <a href=\"https://github.com/bblanchon/pdfium-binaries\">Benoit Blanchon (pdfium-binaries)</a>, "
			               "159.0.8149, %4</li>"
			               "<li><b>Veyon</b> - %5<br>GPL-2.0-or-later, (c) Veyon Community, "
			               "<a href=\"https://veyon.io/\">veyon.io</a></li>"
			               "<li><b>Qt</b> - %6<br>LGPL-3.0, <a href=\"https://www.qt.io/\">qt.io</a></li>"
			               "<li><b>Microsoft Print To PDF</b> - %7</li></ul>")
				.arg(tr("This plugin uses or contains the following software:"),
				     tr("renders the preview and prints the documents; contained in the plugin file."),
				     tr("Binary build by"),
				     tr("unchanged."),
				     tr("the plugin interface and the application the plugin runs in."))
				.arg(tr("user interface library of Veyon, used as installed."),
				     tr("printer driver of Windows, used as installed, not redistributed.")));
		box->addWidget(browser, 1);

		auto* open = new QPushButton(tr("Open the full licence texts of PDFium"));
		connect(open, &QPushButton::clicked, this, [this]() { openPdfiumLicences(); });
#ifndef Q_OS_WIN
		open->setEnabled(false);
#endif
		auto* row = new QHBoxLayout;
		row->addWidget(open);
		row->addStretch();
		box->addLayout(row);

		tabs->addTab(page, tr("Third-party software"));
	}

	auto* buttons = new QHBoxLayout;
	buttons->addStretch();
	auto* close = new QPushButton(tr("Close"));
	close->setDefault(true);
	connect(close, &QPushButton::clicked, this, &QDialog::accept);
	buttons->addWidget(close);
	root->addLayout(buttons);
}

void PrintAboutDialog::openPdfiumLicences()
{
#ifdef Q_OS_WIN
	// the licence texts are part of the plugin file, like pdfium itself: write them next to it
	const QString dir = QDir::toNativeSeparators(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
	                                              + QStringLiteral("/ClassroomPrint"));
	std::wstring path;
	if (PdfRender::extractEmbedded(dir.toStdWString(), path)
	    && QDesktopServices::openUrl(QUrl::fromLocalFile(dir + QStringLiteral("/THIRD-PARTY-LICENSES.txt"))))
		return;
#endif
	QMessageBox::warning(this, windowTitle(), tr("The licence texts could not be opened."));
}
