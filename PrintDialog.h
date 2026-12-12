/*
 * PrintDialog.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Master side: the "Print jobs" window. List of the waiting jobs on the left, preview on the
 * right, printer settings on top, Print / Discard below. The window stays open in the background
 * during the lesson; a new job makes it flash in the taskbar.
 */

#pragma once

#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QWidget>

#include "PdfRender.h"

class PrintJobManager;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QLineEdit;

class PrintDialog : public QWidget
{
	Q_OBJECT
public:
	explicit PrintDialog(PrintJobManager* manager, QWidget* parent = nullptr);
	~PrintDialog() override;

	// Brings the window to the front.
	void present();

protected:
	void resizeEvent(QResizeEvent* event) override;
	void closeEvent(QCloseEvent* event) override;

private:
	void buildUi();
	void refreshPrinters();
	void refreshJobs();
	void refreshHistory();
	void refreshState();
	QStringList selectedKeys() const;
	void onSelectionChanged();
	void showPreview();
	void renderPage();
	void setPreviewText(const QString& text);

	void printSelected();
	void discardSelected();
	void printJob(const QString& key);
	void openInViewer();
	void toggleForceDefault(bool on);
	void saveSettings();

	void onJobAdded(const QString& key);
	void onJobReady(const QString& key);
	void onFetchFailed(const QString& key, const QString& error);

	PrintJobManager* m_manager;

	QComboBox* m_printer = nullptr;
	QSpinBox* m_copies = nullptr;
	QCheckBox* m_duplex = nullptr;
	QCheckBox* m_mono = nullptr;
	QCheckBox* m_auto = nullptr;
	QPushButton* m_force = nullptr;

	QTabWidget* m_tabs = nullptr;
	QTableWidget* m_table = nullptr;
	QTableWidget* m_historyTable = nullptr;

	QScrollArea* m_scroll = nullptr;
	QLabel* m_page = nullptr;
	QPushButton* m_prev = nullptr;
	QPushButton* m_next = nullptr;
	QLabel* m_pageInfo = nullptr;

	QLineEdit* m_pages = nullptr;
	QPushButton* m_printButton = nullptr;
	QPushButton* m_discardButton = nullptr;
	QPushButton* m_viewerButton = nullptr;
	QLabel* m_status = nullptr;

	PdfRender::Document m_doc;
	QString m_docKey;
	int m_pageIndex = 0;
	bool m_pdfOk = false;
	QString m_pdfError;

	QSet<QString> m_pendingPrint;
	QStringList m_tempFiles;
	QTimer m_resizeTimer;
	bool m_loading = false;   // settings are being loaded into the controls
};
