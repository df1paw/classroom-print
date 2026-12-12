/*
 * PrintDialog.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintDialog.h"
#include "PrintAboutDialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QFileInfo>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "ClassroomPrintProtocol.h"
#include "PrintConfig.h"
#include "PrintJobManager.h"
#include "PrinterOutput.h"

#ifdef Q_OS_WIN
#include "PrintCapture.h"
#endif

using namespace PrintProtocol;
namespace Key = PrintConfig::Key;

namespace
{

QString virtualPrinterName()
{
#ifdef Q_OS_WIN
	return QString::fromWCharArray(PrintCapture::PrinterName);
#else
	return QStringLiteral("Klassenzimmer-Druck");
#endif
}

// pdfium.dll is part of the plugin DLL. The first time it is needed it is written to
// %LOCALAPPDATA%\\ClassroomPrint, because Windows can only load a DLL from a file. The version is
// in the file name, so a newer plugin brings its own pdfium.
QString extractPdfium()
{
#ifdef Q_OS_WIN
	const QString dir = QDir::toNativeSeparators(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
	                                              + QStringLiteral("/ClassroomPrint"));
	std::wstring path;
	if (PdfRender::extractEmbedded(dir.toStdWString(), path))
		return QString::fromStdWString(path);
#endif
	return QString();
}

QString sizeText(qint64 bytes)
{
	if (bytes < 1024 * 1024)
		return QStringLiteral("%1 kB").arg(qMax<qint64>(1, bytes / 1024));
	return QStringLiteral("%1 MB").arg(double(bytes) / (1024.0 * 1024.0), 0, 'f', 1);
}

} // namespace

PrintDialog::PrintDialog(PrintJobManager* manager, QWidget* parent) :
	QWidget(parent, Qt::Window),
	m_manager(manager)
{
	setWindowIcon(QIcon(QStringLiteral(":/classroom-print/print.png")));
	setWindowTitle(tr("Print jobs"));
	resize(1100, 680);

#ifdef Q_OS_WIN
	const QString pdfium = extractPdfium();
	if (!pdfium.isEmpty())
		PdfRender::setLibraryPath(pdfium.toStdWString());
#endif

	buildUi();

	connect(m_manager, &PrintJobManager::jobsChanged, this, [this]() { refreshJobs(); });
	connect(m_manager, &PrintJobManager::historyChanged, this, [this]() { refreshHistory(); });
	connect(m_manager, &PrintJobManager::jobAdded, this, [this](const QString& key) { onJobAdded(key); });
	connect(m_manager, &PrintJobManager::jobReady, this, [this](const QString& key) { onJobReady(key); });
	connect(m_manager, &PrintJobManager::fetchFailed, this,
	        [this](const QString& key, const QString& error) { onFetchFailed(key, error); });

	m_resizeTimer.setSingleShot(true);
	m_resizeTimer.setInterval(150);
	connect(&m_resizeTimer, &QTimer::timeout, this, [this]() { renderPage(); });

	refreshPrinters();
	refreshJobs();
	refreshHistory();
}

PrintDialog::~PrintDialog()
{
	for (const QString& path : m_tempFiles)
		QFile::remove(path);
}

void PrintDialog::buildUi()
{
	auto* root = new QVBoxLayout(this);

	// --- settings ------------------------------------------------------------------
	auto* top = new QHBoxLayout;
	top->addWidget(new QLabel(tr("Printer:")));
	m_printer = new QComboBox;
	m_printer->setMinimumWidth(240);
	top->addWidget(m_printer);
	top->addSpacing(12);
	top->addWidget(new QLabel(tr("Copies:")));
	m_copies = new QSpinBox;
	m_copies->setRange(1, 99);
	top->addWidget(m_copies);
	m_duplex = new QCheckBox(tr("Duplex"));
	m_mono = new QCheckBox(tr("Black and white"));
	m_auto = new QCheckBox(tr("Print automatically"));
	top->addWidget(m_duplex);
	top->addWidget(m_mono);
	top->addSpacing(12);
	top->addWidget(m_auto);
	top->addStretch();
	m_force = new QPushButton(tr("Force default printer"));
	m_force->setCheckable(true);
	m_force->setToolTip(tr("Make the virtual printer the default printer on all computers in the list "
	                       "and keep it that way (students cannot change it)"));
	top->addWidget(m_force);
	root->addLayout(top);

	// --- list and preview ---------------------------------------------------------------
	auto* splitter = new QSplitter(Qt::Horizontal);

	m_tabs = new QTabWidget;
	m_table = new QTableWidget(0, 7);
	m_table->setHorizontalHeaderLabels({ tr("Time"), tr("Computer"), tr("Student"), tr("Document"),
	                                     tr("Pages"), tr("Size"), tr("Status") });
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->verticalHeader()->setVisible(false);
	m_table->horizontalHeader()->setStretchLastSection(true);
	m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
	m_tabs->addTab(m_table, tr("Waiting"));

	m_historyTable = new QTableWidget(0, 6);
	m_historyTable->setHorizontalHeaderLabels({ tr("Time"), tr("Computer"), tr("Student"), tr("Document"),
	                                            tr("Result"), tr("Printer") });
	m_historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_historyTable->verticalHeader()->setVisible(false);
	m_historyTable->horizontalHeader()->setStretchLastSection(true);
	m_historyTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
	m_tabs->addTab(m_historyTable, tr("History"));
	splitter->addWidget(m_tabs);

	auto* right = new QWidget;
	auto* rightLayout = new QVBoxLayout(right);
	rightLayout->setContentsMargins(0, 0, 0, 0);
	m_scroll = new QScrollArea;
	m_scroll->setWidgetResizable(true);
	m_scroll->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
	m_scroll->setStyleSheet(QStringLiteral("QScrollArea { background: #707478; }"));
	m_page = new QLabel;
	m_page->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
	m_page->setWordWrap(true);
	m_page->setMargin(10);
	m_scroll->setWidget(m_page);
	rightLayout->addWidget(m_scroll, 1);

	auto* nav = new QHBoxLayout;
	m_prev = new QPushButton(QStringLiteral("◀"));
	m_prev->setToolTip(tr("Previous page"));
	m_next = new QPushButton(QStringLiteral("▶"));
	m_next->setToolTip(tr("Next page"));
	m_pageInfo = new QLabel;
	nav->addStretch();
	nav->addWidget(m_prev);
	nav->addWidget(m_pageInfo);
	nav->addWidget(m_next);
	nav->addStretch();
	rightLayout->addLayout(nav);
	splitter->addWidget(right);
	splitter->setStretchFactor(0, 5);
	splitter->setStretchFactor(1, 4);
	root->addWidget(splitter, 1);

	// --- actions ----------------------------------------------------------------------------
	auto* bottom = new QHBoxLayout;
	bottom->addWidget(new QLabel(tr("Pages to print:")));
	m_pages = new QLineEdit;
	m_pages->setPlaceholderText(tr("all, or e.g. 1-3,5"));
	m_pages->setMaximumWidth(150);
	bottom->addWidget(m_pages);
	bottom->addSpacing(12);
	m_printButton = new QPushButton(tr("Print"));
	m_printButton->setToolTip(tr("Print the selected jobs (Enter)"));
	m_printButton->setDefault(true);
	m_discardButton = new QPushButton(tr("Discard"));
	m_discardButton->setToolTip(tr("Discard the selected jobs (Delete)"));
	m_viewerButton = new QPushButton(tr("Open in PDF viewer"));
	m_viewerButton->setToolTip(tr("Open the selected job with the PDF viewer of this computer"));
	bottom->addWidget(m_printButton);
	bottom->addWidget(m_discardButton);
	bottom->addWidget(m_viewerButton);
	bottom->addStretch();
	m_status = new QLabel;
	bottom->addWidget(m_status);
	auto* aboutButton = new QPushButton(tr("About..."));
	aboutButton->setToolTip(tr("Version, license and third-party software"));
	connect(aboutButton, &QPushButton::clicked, this, [this]() { PrintAboutDialog(this).exec(); });
	bottom->addWidget(aboutButton);
	root->addLayout(bottom);

	// --- wiring -------------------------------------------------------------------------------
	connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() { onSelectionChanged(); });
	connect(m_printButton, &QPushButton::clicked, this, [this]() { printSelected(); });
	connect(m_discardButton, &QPushButton::clicked, this, [this]() { discardSelected(); });
	connect(m_viewerButton, &QPushButton::clicked, this, [this]() { openInViewer(); });
	connect(m_prev, &QPushButton::clicked, this, [this]() { if (m_pageIndex > 0) { --m_pageIndex; renderPage(); } });
	connect(m_next, &QPushButton::clicked, this, [this]() {
		if (m_pageIndex + 1 < m_doc.pageCount()) { ++m_pageIndex; renderPage(); }
	});
	connect(m_force, &QPushButton::clicked, this, [this](bool on) { toggleForceDefault(on); });

	for (const Qt::Key key : { Qt::Key_Return, Qt::Key_Enter })
		connect(new QShortcut(QKeySequence(key), m_table, nullptr, nullptr, Qt::WidgetShortcut),
		        &QShortcut::activated, this, [this]() { printSelected(); });
	connect(new QShortcut(QKeySequence(Qt::Key_Delete), m_table, nullptr, nullptr, Qt::WidgetShortcut),
	        &QShortcut::activated, this, [this]() { discardSelected(); });

	// settings: loaded now, saved when the teacher changes them
	m_loading = true;
	m_copies->setValue(PrintConfig::userValue(Key::Copies, PrintConfig::getInt(Key::Copies, 1)).toInt());
	m_duplex->setChecked(PrintConfig::userValue(Key::Duplex, PrintConfig::getBool(Key::Duplex, false)).toBool());
	m_mono->setChecked(PrintConfig::userValue(Key::Monochrome, PrintConfig::getBool(Key::Monochrome, false)).toBool());
	m_auto->setChecked(PrintConfig::userValue(Key::AutoRelease, PrintConfig::getBool(Key::AutoRelease, false)).toBool());
	m_loading = false;

	connect(m_printer, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { saveSettings(); });
	connect(m_copies, QOverload<int>::of(&QSpinBox::valueChanged), this, [this]() { saveSettings(); });
	connect(m_duplex, &QCheckBox::toggled, this, [this]() { saveSettings(); });
	connect(m_mono, &QCheckBox::toggled, this, [this]() { saveSettings(); });
	connect(m_auto, &QCheckBox::toggled, this, [this]() { saveSettings(); });
}

void PrintDialog::saveSettings()
{
	if (m_loading)
		return;
	PrintConfig::setUserValue(Key::TargetPrinter, m_printer->currentData().toString());
	PrintConfig::setUserValue(Key::Copies, m_copies->value());
	PrintConfig::setUserValue(Key::Duplex, m_duplex->isChecked());
	PrintConfig::setUserValue(Key::Monochrome, m_mono->isChecked());
	PrintConfig::setUserValue(Key::AutoRelease, m_auto->isChecked());
}

void PrintDialog::refreshPrinters()
{
	m_loading = true;
	m_printer->clear();

	QString wanted = PrintConfig::userValue(Key::TargetPrinter, PrintConfig::getString(Key::TargetPrinter)).toString();
#ifdef Q_OS_WIN
	if (wanted.isEmpty())
		wanted = QString::fromStdWString(PrinterOutput::defaultPrinter());
	for (const std::wstring& name : PrinterOutput::listPrinters())
	{
		const QString printer = QString::fromStdWString(name);
		if (printer.compare(virtualPrinterName(), Qt::CaseInsensitive) == 0)
			continue;   // the virtual printer is not a target
		m_printer->addItem(printer, printer);
	}
#endif
	if (m_printer->count() == 0)
		m_printer->addItem(tr("(no printer)"), QString());
	const int index = m_printer->findData(wanted);
	m_printer->setCurrentIndex(index >= 0 ? index : 0);
	m_loading = false;
}

void PrintDialog::present()
{
	refreshPrinters();
	showNormal();
	raise();
	activateWindow();
}

void PrintDialog::closeEvent(QCloseEvent* event)
{
	// Only hide: the window keeps receiving jobs in the background.
	event->ignore();
	hide();
}

void PrintDialog::resizeEvent(QResizeEvent* event)
{
	QWidget::resizeEvent(event);
	m_resizeTimer.start();
}

QStringList PrintDialog::selectedKeys() const
{
	QStringList keys;
	for (const QModelIndex& index : m_table->selectionModel()->selectedRows())
		keys.append(m_table->item(index.row(), 0)->data(Qt::UserRole).toString());
	return keys;
}

void PrintDialog::refreshJobs()
{
	const QStringList selected = selectedKeys();
	const auto jobs = m_manager->jobs();

	const bool blocked = m_table->blockSignals(true);
	m_table->clearSelection();
	m_table->setRowCount(jobs.size());
	int row = 0;
	for (const auto& job : jobs)
	{
		QString status;
		switch (job.state)
		{
		case PrintJobManager::State::Waiting: status = tr("waiting"); break;
		case PrintJobManager::State::Fetching: status = tr("loading"); break;
		default: status = tr("ready"); break;
		}
		const QStringList cells = {
			QDateTime::fromSecsSinceEpoch(job.received).toString(QStringLiteral("HH:mm:ss")),
			job.computer, job.student, job.document, QString::number(job.pages), sizeText(job.bytes), status
		};
		for (int column = 0; column < cells.size(); ++column)
		{
			auto* item = m_table->item(row, column);
			if (!item)
			{
				item = new QTableWidgetItem;
				m_table->setItem(row, column, item);
			}
			item->setText(cells[column]);
			if (column == 0)
				item->setData(Qt::UserRole, job.key);
		}
		if (selected.contains(job.key))
			m_table->selectionModel()->select(m_table->model()->index(row, 0),
			                                  QItemSelectionModel::Select | QItemSelectionModel::Rows);
		++row;
	}
	m_table->blockSignals(blocked);

	m_tabs->setTabText(0, jobs.isEmpty() ? tr("Waiting") : tr("Waiting") + QStringLiteral(" (%1)").arg(jobs.size()));
	setWindowTitle(jobs.isEmpty() ? tr("Print jobs") : tr("Print jobs (%1)").arg(jobs.size()));

	onSelectionChanged();
	refreshState();
}

void PrintDialog::refreshHistory()
{
	const auto history = m_manager->history();
	m_historyTable->setRowCount(history.size());
	int row = 0;
	for (const auto& entry : history)
	{
		const QStringList cells = {
			entry.time.toString(QStringLiteral("HH:mm:ss")), entry.computer, entry.student, entry.document,
			entry.outcome == OutcomePrinted ? tr("Printed") : tr("Discarded"), entry.printer
		};
		for (int column = 0; column < cells.size(); ++column)
		{
			auto* item = m_historyTable->item(row, column);
			if (!item)
			{
				item = new QTableWidgetItem;
				m_historyTable->setItem(row, column, item);
			}
			item->setText(cells[column]);
		}
		++row;
	}
}

void PrintDialog::refreshState()
{
	const int forced = m_manager->forceActiveCount();
	{
		const bool blocked = m_force->blockSignals(true);
		m_force->setChecked(forced > 0);
		m_force->blockSignals(blocked);
	}
	const int waiting = m_table->rowCount();
	const int selected = selectedKeys().size();
	QString text = tr("%1 job(s) waiting, %2 selected").arg(waiting).arg(selected);
	if (forced > 0)
		text += QStringLiteral("  |  ") + tr("Default printer forced on %1 computer(s)").arg(forced);
	m_status->setText(text);
}

void PrintDialog::onSelectionChanged()
{
	const QStringList keys = selectedKeys();
	const bool any = !keys.isEmpty();
	m_printButton->setEnabled(any);
	m_discardButton->setEnabled(any);
	m_viewerButton->setEnabled(keys.size() == 1);
	m_pages->setEnabled(keys.size() == 1);
	if (keys.size() != 1)
		m_pages->clear();
	showPreview();
	refreshState();
}

void PrintDialog::setPreviewText(const QString& text)
{
	m_page->setPixmap(QPixmap());
	m_page->setText(QStringLiteral("<span style=\"color:#e8e8e8\">%1</span>").arg(text.toHtmlEscaped()
	                                                                                 .replace(QLatin1Char('\n'), QStringLiteral("<br>"))));
	m_pageInfo->clear();
	m_prev->setEnabled(false);
	m_next->setEnabled(false);
}

void PrintDialog::showPreview()
{
	const QStringList keys = selectedKeys();
	if (keys.size() != 1)
	{
		m_doc.close();
		m_docKey.clear();
		setPreviewText(m_table->rowCount() == 0
		                   ? tr("No print jobs. Students print to the printer \"%1\".").arg(virtualPrinterName())
		                   : tr("Select a job to see the preview."));
		return;
	}

	const QString key = keys.first();
	const auto* job = m_manager->job(key);
	if (!job)
		return;

	if (job->state != PrintJobManager::State::Ready)
	{
		m_doc.close();
		m_docKey.clear();
		setPreviewText(tr("Loading the document ..."));
		m_manager->fetch(key);
		return;
	}

	if (m_docKey != key)
	{
		std::wstring error;
		m_pdfOk = m_doc.open(std::string(job->data.constData(), size_t(job->data.size())), &error);
		m_pdfError = QString::fromStdWString(error);
		m_docKey = m_pdfOk ? key : QString();
		m_pageIndex = 0;
	}
	if (!m_pdfOk)
	{
		setPreviewText(tr("The preview needs the PDF library pdfium, which could not be loaded.\n\nUse \"Open in PDF viewer\" instead.\n\n%1")
		                   .arg(m_pdfError));
		return;
	}
	renderPage();
}

void PrintDialog::renderPage()
{
	if (m_docKey.isEmpty() || m_doc.pageCount() == 0)
		return;

	const int width = qMax(200, m_scroll->viewport()->width() - 30);
	int height = 0;
	std::vector<unsigned char> pixels;
	if (!m_doc.renderBitmap(m_pageIndex, width, height, pixels))
		return;

	const QImage image(pixels.data(), width, height, width * 4, QImage::Format_RGB32);
	m_page->setText(QString());
	m_page->setPixmap(QPixmap::fromImage(image.copy()));
	m_pageInfo->setText(tr("Page %1 of %2").arg(m_pageIndex + 1).arg(m_doc.pageCount()));
	m_prev->setEnabled(m_pageIndex > 0);
	m_next->setEnabled(m_pageIndex + 1 < m_doc.pageCount());
}

void PrintDialog::printSelected()
{
	const QStringList keys = selectedKeys();
	if (keys.isEmpty())
		return;
	if (m_printer->currentData().toString().isEmpty())
	{
		QMessageBox::warning(this, tr("Printing failed"), tr("No printer is selected."));
		return;
	}

	// several jobs: all pages of each; one job: the page selection applies
	if (keys.size() == 1 && !m_pages->text().trimmed().isEmpty())
	{
		const auto* job = m_manager->job(keys.first());
		if (job && job->state == PrintJobManager::State::Ready)
		{
			PdfRender::Document document;
			std::vector<int> pages;
			if (document.open(std::string(job->data.constData(), size_t(job->data.size())))
			    && !PrinterOutput::parsePageRange(m_pages->text().toStdWString(), document.pageCount(), pages))
			{
				QMessageBox::warning(this, tr("Printing failed"), tr("The page selection is not valid (example: 1-3,5)."));
				return;
			}
		}
	}

	for (const QString& key : keys)
	{
		const auto* job = m_manager->job(key);
		if (!job)
			continue;
		m_pendingPrint.insert(key);
		if (job->state == PrintJobManager::State::Ready)
			printJob(key);
		else
			m_manager->fetch(key);
	}
}

void PrintDialog::discardSelected()
{
	for (const QString& key : selectedKeys())
	{
		m_pendingPrint.remove(key);
		m_manager->release(key, OutcomeDiscarded, QString());
	}
}

void PrintDialog::printJob(const QString& key)
{
	m_pendingPrint.remove(key);
	const auto* job = m_manager->job(key);
	if (!job || job->state != PrintJobManager::State::Ready)
		return;

	const QString printer = m_printer->currentData().toString();
	if (printer.isEmpty())
		return;

#ifdef Q_OS_WIN
	PrinterOutput::Options options;
	options.printer = printer.toStdWString();
	options.title = job->document.toStdWString();
	options.copies = m_copies->value();
	options.duplex = m_duplex->isChecked();
	options.monochrome = m_mono->isChecked();

	const std::string pdf(job->data.constData(), size_t(job->data.size()));

	// the page selection is only meant for a single selected job
	if (selectedKeys().size() == 1 && selectedKeys().first() == key && !m_pages->text().trimmed().isEmpty())
	{
		PdfRender::Document document;
		if (document.open(pdf))
			PrinterOutput::parsePageRange(m_pages->text().toStdWString(), document.pageCount(), options.pages);
	}

	std::wstring error;
	if (PrinterOutput::printPdf(pdf, options, error))
		m_manager->release(key, OutcomePrinted, printer);
	else
		QMessageBox::warning(this, tr("Printing failed"),
		                     tr("The job \"%1\" could not be printed:\n\n%2").arg(job->document, QString::fromStdWString(error)));
#endif
}

void PrintDialog::openInViewer()
{
	const QStringList keys = selectedKeys();
	if (keys.size() != 1)
		return;
	const auto* job = m_manager->job(keys.first());
	if (!job)
		return;
	if (job->state != PrintJobManager::State::Ready)
	{
		m_pendingPrint.remove(keys.first());
		m_manager->fetch(keys.first());
		return;
	}

	const QString path = QDir::temp().filePath(QStringLiteral("classroom-print-%1.pdf").arg(job->id));
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly) || file.write(job->data) != job->data.size()
	    || !QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
	{
		QMessageBox::warning(this, tr("Printing failed"), tr("The PDF could not be opened with the PDF viewer."));
		return;
	}
	m_tempFiles.append(path);
}

void PrintDialog::toggleForceDefault(bool on)
{
	m_manager->sendToAll(on ? ForceDefaultPrinterCommand : ReleaseDefaultPrinterCommand);
}

void PrintDialog::onJobAdded(const QString& key)
{
	// new job: announce it
	if (!isVisible())
		showMinimized();
	if (!isActiveWindow())
		QApplication::alert(this, 0);
	if (PrintConfig::getBool(Key::SoundOnNewJob, true))
		QApplication::beep();

	if (m_auto->isChecked() && !m_printer->currentData().toString().isEmpty())
	{
		m_pendingPrint.insert(key);
		m_manager->fetch(key);
	}
}

void PrintDialog::onJobReady(const QString& key)
{
	if (m_pendingPrint.contains(key))
		printJob(key);

	const QStringList keys = selectedKeys();
	if (keys.size() == 1 && keys.first() == key)
		showPreview();
}

void PrintDialog::onFetchFailed(const QString& key, const QString& error)
{
	m_pendingPrint.remove(key);
	m_status->setText(error);
}
