/*
 * PrintConfigurationPage.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintConfigurationPage.h"
#include "PrintAboutDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

#include "PrintConfig.h"

#ifdef Q_OS_WIN
#include "PrintCapture.h"
#endif

namespace Key = PrintConfig::Key;

namespace
{

QString logPath()
{
#ifdef Q_OS_WIN
	return QString::fromStdWString(PrintCapture::defaultStoreDirectory()).section(QLatin1Char('\\'), 0, -2)
	       + QStringLiteral("\\classroom-print.log");
#else
	return QString();
#endif
}

} // namespace

PrintConfigurationPage::PrintConfigurationPage(QWidget* parent) :
	ConfigurationPage(parent)
{
	setWindowTitle(tr("Classroom Print"));
	setWindowIcon(QIcon(QStringLiteral(":/classroom-print/print.png")));

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(0, 0, 0, 0);
	auto* scroll = new QScrollArea(this);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	outer->addWidget(scroll);

	auto* content = new QWidget;
	scroll->setWidget(content);
	auto* page = new QVBoxLayout(content);

	auto* title = new QLabel(tr("<b>Classroom Print</b> - virtual printer on the student computers; the teacher reviews "
	                            "every print job and sends it to a printer or discards it"));
	title->setWordWrap(true);
	page->addWidget(title);

	// --- student computer -----------------------------------------------------------------
	{
		auto* group = new QGroupBox(tr("Student computer (this computer, if students work here)"));
		auto* box = new QVBoxLayout(group);
		addMode(box, tr("Virtual printer \"Klassenzimmer-Druck\" on this computer:"), Key::PrinterMode);
		addSpin(box, tr("Keep print jobs for:"), tr(" hours"), Key::RetentionHours, 1, 720, 24);
		addSpin(box, tr("Largest print job:"), tr(" MB"), Key::MaxJobMegabytes, 1, 2048, 256);
		m_showNotice = addCheck(box, tr("Show a notice on the student computer (job sent, printed, discarded)"),
		                        Key::ShowStudentNotice, true);
		m_noticeSeconds = addSpin(box, tr("Show the notice for:"), tr(" seconds"), Key::NoticeSeconds, 1, 60, 6);
		auto* hint = new QLabel(tr("The jobs wait on the student computer, readable only for administrators, until the "
		                           "teacher prints or discards them or the retention time is over. The student computer "
		                           "needs the Veyon Server restart to apply a change. Without any setting the printer is set up "
		                           "automatically on every computer that has no Veyon Master."));
		hint->setWordWrap(true);
		box->addWidget(hint);
		page->addWidget(group);
	}

	// --- teacher computer ---------------------------------------------------------------------
	{
		auto* group = new QGroupBox(tr("Teacher computer (Master): defaults"));
		auto* box = new QVBoxLayout(group);
		addLine(box, tr("Target printer:"), tr("empty = the default printer of the teacher computer"), Key::TargetPrinter);
		addSpin(box, tr("Copies:"), QString(), Key::Copies, 1, 99, 1);
		addCheck(box, tr("Duplex (long edge)"), Key::Duplex, false);
		addCheck(box, tr("Black and white"), Key::Monochrome, false);
		addCheck(box, tr("Print new jobs automatically (no review)"), Key::AutoRelease, false);
		addCheck(box, tr("Sound when a new job arrives"), Key::SoundOnNewJob, true);
		addSpin(box, tr("Ask the student computers every:"), tr(" seconds"), Key::PollSeconds, 1, 60, 3);
		m_history = addCheck(box, tr("Keep a history (history.csv in the Veyon folder of the teacher's user profile)"),
		                     Key::HistoryEnabled, true);
		m_historyNames = addCheck(box, tr("Names of the students in the history (otherwise only the computer name)"),
		                          Key::HistoryWithNames, true);
		auto* hint = new QLabel(tr("The teacher sees the documents of the students. Tell the students that print jobs "
		                           "are reviewed."));
		hint->setWordWrap(true);
		box->addWidget(hint);
		page->addWidget(group);
	}

	// --- test on this computer ------------------------------------------------------------------
	{
		auto* group = new QGroupBox(tr("Test on this computer (administrator rights needed)"));
		auto* box = new QVBoxLayout(group);
		auto* row = new QHBoxLayout;
		auto* install = new QPushButton(tr("Set up printer now"));
		auto* remove = new QPushButton(tr("Remove printer"));
		auto* folder = new QPushButton(tr("Open job folder"));
		row->addWidget(install);
		row->addWidget(remove);
		row->addWidget(folder);
		row->addStretch();
		box->addLayout(row);
		m_state = new QLabel;
		box->addWidget(m_state);
		connect(install, &QPushButton::clicked, this, [this]() { runLocal(true); });
		connect(remove, &QPushButton::clicked, this, [this]() { runLocal(false); });
		connect(folder, &QPushButton::clicked, this, []()
		{
#ifdef Q_OS_WIN
			const QString dir = QString::fromStdWString(PrintCapture::defaultStoreDirectory());
			QDir().mkpath(dir);
			QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
#endif
		});
		page->addWidget(group);
	}

	// --- log ---------------------------------------------------------------------------------------
	{
		auto* group = new QGroupBox(tr("Log"));
		auto* box = new QVBoxLayout(group);
		m_log = new QPlainTextEdit;
		m_log->setReadOnly(true);
		m_log->setMinimumHeight(120);
		box->addWidget(m_log);
		auto* row = new QHBoxLayout;
		auto* refresh = new QPushButton(tr("Refresh"));
		row->addWidget(refresh);
		row->addStretch();
		box->addLayout(row);
		box->addWidget(new QLabel(tr("Log file of this computer: %1").arg(logPath())));
		connect(refresh, &QPushButton::clicked, this, [this]() { refreshLog(); });
		page->addWidget(group);
	}

	auto* copyright = new QLabel(QStringLiteral("(c) by <a href=\"https://www.andreas-weller.de/\">Andreas Weller</a>"));
	copyright->setTextFormat(Qt::RichText);
	copyright->setTextInteractionFlags(Qt::TextBrowserInteraction);
	copyright->setOpenExternalLinks(true);
	auto* aboutRow = new QHBoxLayout;
	aboutRow->addWidget(copyright, 1);
	auto* about = new QPushButton(tr("About and license..."));
	connect(about, &QPushButton::clicked, this, [this]() { PrintAboutDialog(this).exec(); });
	aboutRow->addWidget(about);
	page->addLayout(aboutRow);
	page->addStretch();

	resetWidgets();
}

QCheckBox* PrintConfigurationPage::addCheck(QLayout* layout, const QString& text, const char* key, bool defaultValue)
{
	auto* box = new QCheckBox(text);
	layout->addWidget(box);
	m_loaders.push_back([box, key, defaultValue]()
	{
		const QSignalBlocker blocker(box);
		box->setChecked(PrintConfig::getBool(key, defaultValue));
	});
	connect(box, &QCheckBox::toggled, this, [this, key](bool on)
	{
		PrintConfig::setBool(key, on);
		changed();
	});
	return box;
}

QLineEdit* PrintConfigurationPage::addLine(QLayout* layout, const QString& label, const QString& placeholder,
                                           const char* key)
{
	auto* row = new QHBoxLayout;
	row->addWidget(new QLabel(label));
	auto* edit = new QLineEdit;
	edit->setPlaceholderText(placeholder);
	row->addWidget(edit, 1);
	static_cast<QBoxLayout*>(layout)->addLayout(row);
	m_loaders.push_back([edit, key]()
	{
		const QSignalBlocker blocker(edit);
		edit->setText(PrintConfig::getString(key));
	});
	connect(edit, &QLineEdit::textChanged, this, [this, key](const QString& text)
	{
		PrintConfig::setString(key, text);
		changed();
	});
	return edit;
}

QComboBox* PrintConfigurationPage::addMode(QLayout* layout, const QString& label, const char* key)
{
	auto* row = new QHBoxLayout;
	row->addWidget(new QLabel(label));
	auto* combo = new QComboBox;
	combo->addItem(tr("Automatic (on student computers, not on teacher computers)"), PrintConfig::PrinterAutomatic);
	combo->addItem(tr("Always"), PrintConfig::PrinterAlways);
	combo->addItem(tr("Never"), PrintConfig::PrinterNever);
	row->addWidget(combo);
	row->addStretch();
	static_cast<QBoxLayout*>(layout)->addLayout(row);
	m_loaders.push_back([combo, key]()
	{
		const QSignalBlocker blocker(combo);
		const int index = combo->findData(PrintConfig::getInt(key, PrintConfig::PrinterAutomatic));
		combo->setCurrentIndex(index >= 0 ? index : 0);
	});
	connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, combo, key](int)
	{
		PrintConfig::setInt(key, combo->currentData().toInt());
		changed();
	});
	return combo;
}

QSpinBox* PrintConfigurationPage::addSpin(QLayout* layout, const QString& label, const QString& suffix,
                                          const char* key, int minimum, int maximum, int defaultValue)
{
	auto* row = new QHBoxLayout;
	row->addWidget(new QLabel(label));
	auto* spin = new QSpinBox;
	spin->setRange(minimum, maximum);
	spin->setSuffix(suffix);
	row->addWidget(spin);
	row->addStretch();
	static_cast<QBoxLayout*>(layout)->addLayout(row);
	m_loaders.push_back([spin, key, defaultValue]()
	{
		const QSignalBlocker blocker(spin);
		spin->setValue(PrintConfig::getInt(key, defaultValue));
	});
	connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, key](int v)
	{
		PrintConfig::setInt(key, v);
		changed();
	});
	return spin;
}

void PrintConfigurationPage::changed()
{
	updateEnabled();
	Q_EMIT widgetsChanged();
}

void PrintConfigurationPage::updateEnabled()
{
	if (!m_showNotice)
		return;
	m_noticeSeconds->setEnabled(m_showNotice->isChecked());
	m_historyNames->setEnabled(m_history->isChecked());
}

void PrintConfigurationPage::resetWidgets()
{
	for (const auto& load : m_loaders)
		load();
	updateEnabled();
}

void PrintConfigurationPage::connectWidgetsToProperties()
{
	// The widgets write their values themselves (see add*), nothing to connect here.
	updateEnabled();
}

void PrintConfigurationPage::applyConfiguration()
{
	// The settings are part of the Veyon configuration the Configurator saves.
}

void PrintConfigurationPage::showEvent(QShowEvent* event)
{
	ConfigurationPage::showEvent(event);
	refreshLog();
}

void PrintConfigurationPage::refreshLog()
{
	if (!m_log)
		return;
	QFile file(logPath());
	QString text;
	if (file.open(QIODevice::ReadOnly))
	{
		const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
		text = lines.mid(qMax(0, lines.size() - 200)).join(QLatin1Char('\n'));
	}
	m_log->setPlainText(text);
	m_log->verticalScrollBar()->setValue(m_log->verticalScrollBar()->maximum());
}

void PrintConfigurationPage::runLocal(bool install)
{
#ifdef Q_OS_WIN
	std::wstring error;
	const bool ok = install ? PrintCapture::installPrinter(error) : PrintCapture::removePrinter(error);
	m_state->setText(ok ? (install ? tr("Printer set up.") : tr("Printer removed."))
	                    : tr("Failed: %1").arg(QString::fromStdWString(error)));
#else
	Q_UNUSED(install)
#endif
	refreshLog();
}
