/*
 * ClassroomPrintPlugin.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "ClassroomPrintPlugin.h"

#include "ClassroomPrintProtocol.h"
#include "PrintConfig.h"
#include "PrintConfigurationPage.h"
#include "PrintDialog.h"
#include "PrintJobManager.h"
#include "PrintJobStore.h"
#include "PrintNotice.h"
#include "PrintTranslator.h"

#include <QFile>

#include "FeatureWorkerManagerShim.h"
#include "VeyonServerInterface.h"

#ifdef Q_OS_WIN
#include "DefaultPrinter.h"
#include "PrintCapture.h"
#include <windows.h>
#endif

using namespace PrintProtocol;

// Feature UIDs are part of the protocol and must not change.
static const char* UID_PARENT  = "c1a55a10-0b57-4c6e-9d0e-6f3a2a7b10a1";
static const char* UID_SHOW    = "d2b66b21-1c68-4d7f-8e1f-704b3b8c21b2";
static const char* UID_FORCE   = "e3c77c32-2d79-4e80-9f20-815c4c9d32c3";
static const char* UID_RELEASE = "f4d88d43-3e8a-4f91-a031-926d5dae43d4";
// Hidden feature that carries notices and the default printer to the Worker on the student
// computer (see Classroom Guard: it must not be a visible feature, whose UID the Master shows as
// "active" while a Worker runs for it).
static const char* UID_NOTICE  = "a5e99e54-4f9b-40a2-b142-a37e6ebf54e5";

static const char* ICON = ":/classroom-print/print.png";

static Feature::Uid uidOf(const char* text)
{
	return Feature::Uid(QLatin1String(text));
}

#ifdef Q_OS_WIN
namespace
{

QString processName()
{
	wchar_t path[MAX_PATH] = {};
	const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
		return {};
	const wchar_t* name = path;
	for (const wchar_t* p = path; *p; ++p)
		if (*p == L'\\' || *p == L'/')
			name = p + 1;
	return QString::fromWCharArray(name).toLower();
}

// True inside the Veyon Server process (the Service on the student computer). The Master, the
// Configurator and the Worker load the plugin as well and must not touch printers.
bool isVeyonServerProcess()
{
	return processName() == QLatin1String("veyon-server.exe");
}

bool isVeyonWorkerProcess()
{
	return processName() == QLatin1String("veyon-worker.exe");
}

// A computer with a Veyon Master is a teacher computer: the folder of veyon-server.exe then
// also holds veyon-master.exe.
bool isTeacherComputer()
{
	wchar_t path[MAX_PATH] = {};
	const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
		return false;
	QString folder = QString::fromWCharArray(path);
	folder.truncate(folder.lastIndexOf(QLatin1Char('\\')) + 1);
	return QFile::exists(folder + QStringLiteral("veyon-master.exe"));
}

// Should the virtual printer exist on this computer?
//   1. HKLM\SOFTWARE\ClassroomPrint  Enabled (DWORD): 1 = yes, 0 = no   (for tests and scripts)
//   2. setting "PrinterMode" of the Configurator page: always / never
//   3. automatic (the default): yes, unless this is a teacher computer
bool isPrinterEnabled()
{
	DWORD value = 0, size = sizeof value, type = 0;
	HKEY key = nullptr;
	if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ClassroomPrint", 0, KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS)
	{
		const LONG rc = RegQueryValueExW(key, L"Enabled", nullptr, &type, reinterpret_cast<LPBYTE>(&value), &size);
		RegCloseKey(key);
		if (rc == ERROR_SUCCESS && type == REG_DWORD)
			return value == 1;
	}

	switch (PrintConfig::getInt(PrintConfig::Key::PrinterMode, PrintConfig::PrinterAutomatic))
	{
	case PrintConfig::PrinterAlways: return true;
	case PrintConfig::PrinterNever: return false;
	default: return !isTeacherComputer();
	}
}

} // namespace
#endif

static FeatureList makeFeatureList()
{
	PrintTranslator::installIfGerman();

	const Feature::Flags flags = Feature::Flag::Action | Feature::Flag::AllComponents;

	// The toolbar button opens a menu with the entries below; it is not a Mode feature (Veyon
	// stops all other features whenever a Mode starts).
	const Feature parent(
		QStringLiteral("ClassroomPrint"), flags, uidOf(UID_PARENT), Feature::Uid(),
		ClassroomPrintPlugin::tr("Print Jobs"), {},
		ClassroomPrintPlugin::tr("Review print jobs of the students and send them to a printer or discard them"),
		QLatin1String(ICON));

	const Feature show(
		QStringLiteral("ClassroomPrintShow"), flags, uidOf(UID_SHOW), uidOf(UID_PARENT),
		ClassroomPrintPlugin::tr("Show Print Jobs"), {},
		ClassroomPrintPlugin::tr("Open the list of print jobs of the students"),
		QLatin1String(ICON));

	const Feature force(
		QStringLiteral("ClassroomPrintForceDefault"), flags, uidOf(UID_FORCE), uidOf(UID_PARENT),
		ClassroomPrintPlugin::tr("Make Virtual Printer the Default"), {},
		ClassroomPrintPlugin::tr("Make the virtual printer the default printer on the selected computers and keep it that way"),
		QLatin1String(ICON));

	const Feature release(
		QStringLiteral("ClassroomPrintReleaseDefault"), flags, uidOf(UID_RELEASE), uidOf(UID_PARENT),
		ClassroomPrintPlugin::tr("Release Default Printer"), {},
		ClassroomPrintPlugin::tr("Let the students choose their default printer again on the selected computers"),
		QLatin1String(ICON));

	// No Master flag, Meta, no name and no icon: invisible in the Master.
	const Feature notice(
		QStringLiteral("ClassroomPrintNotice"),
		Feature::Flag::Meta | Feature::Flag::Service | Feature::Flag::Worker,
		uidOf(UID_NOTICE), Feature::Uid(), QString(), QString(), QString(), QString());

	FeatureList list;
	list.append(parent);
	list.append(show);
	list.append(force);
	list.append(release);
	list.append(notice);
	return list;
}

ClassroomPrintPlugin::ClassroomPrintPlugin(QObject* parent) :
	QObject(parent),
	m_features(makeFeatureList())
{
	// From the event loop: the Server is completely up by then.
	QMetaObject::invokeMethod(this, "onStartup", Qt::QueuedConnection);
}

ClassroomPrintPlugin::~ClassroomPrintPlugin()
{
#ifdef Q_OS_WIN
	if (m_captureStarted)
		PrintCapture::stop();
#endif
	delete m_dialog.data();
}

bool ClassroomPrintPlugin::isOwnFeature(Feature::Uid featureUid) const
{
	for (const Feature& feature : m_features)
		if (feature.uid() == featureUid)
			return true;
	return false;
}

ConfigurationPage* ClassroomPrintPlugin::createConfigurationPage()
{
	return new PrintConfigurationPage();
}

// ---------------------------------------------------------------------------------------------
// Service: set up the printer, receive the jobs
// ---------------------------------------------------------------------------------------------

void ClassroomPrintPlugin::onStartup()
{
#ifdef Q_OS_WIN
	if (!isVeyonServerProcess() || !isPrinterEnabled())
		return;

	std::wstring error;
	if (!PrintCapture::installPrinter(error))
		return;   // already logged; no point in listening without a printer

	PrintCapture::setLimits(PrintConfig::getInt(PrintConfig::Key::RetentionHours, 24),
	                        quint64(qBound(1, PrintConfig::getInt(PrintConfig::Key::MaxJobMegabytes, 256), 2048))
	                            * 1024ull * 1024ull);

	// a job has arrived: tell the student (needs the Server pointer, which the first request of a
	// Master provides)
	PrintCapture::setJobCallback([this](const std::wstring& document, unsigned) {
		const QString name = QString::fromStdWString(document);
		QMetaObject::invokeMethod(this, [this, name]() { notifyStudent(NoticeJobReceivedCommand, name); },
		                          Qt::QueuedConnection);
	});

	m_captureStarted = PrintCapture::start(PrintCapture::defaultStoreDirectory());
#endif
}

void ClassroomPrintPlugin::notifyStudent(int command, const QString& document)
{
	if (!m_server || !PrintConfig::getBool(PrintConfig::Key::ShowStudentNotice, true))
		return;

	// One fixed, hidden feature UID, so a single Worker process serves all notices.
	FeatureMessage message(uidOf(UID_NOTICE), static_cast<Commands>(command));
	message.addArgument(Argument::Document, document);
	message.addArgument(Argument::NoticeSeconds, qBound(1, PrintConfig::getInt(PrintConfig::Key::NoticeSeconds, 6), 60));
	m_server->featureWorkerManager().sendMessageToUnmanagedSessionWorker(message);
}

void ClassroomPrintPlugin::sendApplyDefault(bool on)
{
	if (!m_server)
		return;
	FeatureMessage message(uidOf(UID_NOTICE), ApplyDefaultPrinterCommand);
	message.addArgument(Argument::Enable, on);
	m_server->featureWorkerManager().sendMessageToUnmanagedSessionWorker(message);
}

void ClassroomPrintPlugin::setForceDefault(bool on)
{
	// Without the virtual printer on this computer there is nothing to force.
	m_forceDefault = on && m_captureStarted;

	if (m_forceDefault)
	{
		if (!m_forceTimer)
		{
			// The Worker holds the setting only while it runs (not after a logoff); the Service
			// tells it again from time to time.
			m_forceTimer = new QTimer(this);
			connect(m_forceTimer, &QTimer::timeout, this, [this]() { sendApplyDefault(true); });
		}
		m_forceTimer->start(10 * 1000);
		sendApplyDefault(true);
	}
	else
	{
		if (m_forceTimer)
			m_forceTimer->stop();
		sendApplyDefault(false);
	}
}

bool ClassroomPrintPlugin::handleFeatureMessage(VeyonServerInterface& server, const MessageContext& messageContext,
                                                const FeatureMessage& message)
{
	if (!isOwnFeature(message.featureUid()))
		return false;

	m_server = &server;

	switch (VEYON_DECODE_COMMAND(message, Commands))
	{
	case ListJobsCommand:
	{
		QVariantList jobs;
		for (const PrintJobStore::Job& job : PrintJobStore::list())
			jobs.append(job.toMap());

		FeatureMessage reply(message.featureUid(), JobListCommand);
		reply.addArgument(Argument::Jobs, jobs);
		reply.addArgument(Argument::ForceActive, m_forceDefault);
		server.sendFeatureMessageReply(messageContext, reply);
		return true;
	}

	case GetChunkCommand:
	{
		const QString id = message.argument(Argument::JobId).toString();
		const qint64 offset = message.argument(Argument::Offset).toLongLong();

		FeatureMessage reply(message.featureUid(), ChunkCommand);
		reply.addArgument(Argument::JobId, id);
		QByteArray data;
		qint64 total = 0;
		if (PrintJobStore::readChunk(id, offset, ChunkBytes, data, total))
		{
			reply.addArgument(Argument::Offset, qlonglong(offset));
			reply.addArgument(Argument::Total, qlonglong(total));
			reply.addArgument(Argument::Data, data);
		}
		else
			reply.addArgument(Argument::Error, QStringLiteral("job not found"));
		server.sendFeatureMessageReply(messageContext, reply);
		return true;
	}

	case ReleaseJobCommand:
	{
		const QString id = message.argument(Argument::JobId).toString();
		QString document = message.argument(Argument::Document).toString();
		PrintJobStore::Job job;
		if (PrintJobStore::find(id, job))
			document = job.document;   // what the student really printed

		if (PrintJobStore::remove(id) && message.argument(Argument::ShowNotice).toBool())
			notifyStudent(message.argument(Argument::Outcome).toInt() == OutcomePrinted ? NoticeJobPrintedCommand
			                                                                             : NoticeJobDiscardedCommand,
			              document);
		return true;
	}

	case ForceDefaultPrinterCommand:
		setForceDefault(true);
		return true;

	case ReleaseDefaultPrinterCommand:
		setForceDefault(false);
		return true;

	default:
		break;
	}
	return false;
}

bool ClassroomPrintPlugin::isFeatureActive(VeyonServerInterface& server, Feature::Uid featureUid) const
{
	Q_UNUSED(server)
	// The toolbar button of the plugin is pressed while the virtual printer is forced as default.
	return m_forceDefault && featureUid == uidOf(UID_PARENT);
}

// ---------------------------------------------------------------------------------------------
// Worker (student's session): notices and default printer
// ---------------------------------------------------------------------------------------------

bool ClassroomPrintPlugin::handleFeatureMessage(VeyonWorkerInterface& worker, const FeatureMessage& message)
{
	Q_UNUSED(worker)
	if (message.featureUid() != uidOf(UID_NOTICE))
		return false;

	const QString document = message.argument(Argument::Document).toString();
	const QString shown = document.isEmpty() ? tr("print job") : document;
	const int seconds = message.hasArgument(Argument::NoticeSeconds) ? message.argument(Argument::NoticeSeconds).toInt() : 6;

	switch (VEYON_DECODE_COMMAND(message, Commands))
	{
	case NoticeJobReceivedCommand:
		PrintNotice::show(tr("Your print job \"%1\" was sent to your teacher.").arg(shown), seconds);
		return true;
	case NoticeJobPrintedCommand:
		PrintNotice::show(tr("Your print job \"%1\" was printed.").arg(shown), seconds);
		return true;
	case NoticeJobDiscardedCommand:
		PrintNotice::show(tr("Your print job \"%1\" was not printed by your teacher.").arg(shown), seconds);
		return true;

	case ApplyDefaultPrinterCommand:
	{
#ifdef Q_OS_WIN
		const bool on = message.argument(Argument::Enable).toBool();
		const std::wstring name = PrintCapture::PrinterName;
		if (on)
		{
			if (!m_enforceTimer)
			{
				// the student can change the default printer; it is set back within seconds
				m_enforceTimer = new QTimer(this);
				connect(m_enforceTimer, &QTimer::timeout, this, []() {
					DefaultPrinter::apply(true, std::wstring(PrintCapture::PrinterName));
				});
			}
			if (!m_enforceTimer->isActive())
				m_enforceTimer->start(3000);
			DefaultPrinter::apply(true, name);
		}
		else
		{
			if (m_enforceTimer)
				m_enforceTimer->stop();
			DefaultPrinter::apply(false, name);
		}
#endif
		return true;
	}

	default:
		break;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// Master: toolbar features
// ---------------------------------------------------------------------------------------------

bool ClassroomPrintPlugin::controlFeature(Feature::Uid featureUid, Operation operation,
                                          const QVariantMap& arguments,
                                          const ComputerControlInterfaceList& computerControlInterfaces)
{
	Q_UNUSED(arguments)

	// Veyon sends Stop to every feature whenever another mode starts and when the Master closes;
	// that must not change anything here.
	if (operation != Operation::Start || !isOwnFeature(featureUid))
		return false;

	if (featureUid == uidOf(UID_FORCE) || featureUid == uidOf(UID_RELEASE))
	{
		sendFeatureMessage(FeatureMessage(featureUid, featureUid == uidOf(UID_FORCE) ? ForceDefaultPrinterCommand
		                                                                              : ReleaseDefaultPrinterCommand),
		                   computerControlInterfaces);
		if (m_manager)
			m_manager->addInterfaces(computerControlInterfaces);
		return true;
	}

	if (featureUid == uidOf(UID_SHOW) || featureUid == uidOf(UID_PARENT))
	{
		if (!m_manager)
			m_manager = new PrintJobManager(uidOf(UID_SHOW), this);
		m_manager->addInterfaces(computerControlInterfaces);

		if (!m_dialog)
			m_dialog = new PrintDialog(m_manager);
		m_dialog->present();
		return true;
	}

	return false;
}

bool ClassroomPrintPlugin::handleFeatureMessage(ComputerControlInterface::Pointer computerControlInterface,
                                                const FeatureMessage& message)
{
	if (!isOwnFeature(message.featureUid()) || !m_manager)
		return false;
	m_manager->handleReply(computerControlInterface, message);
	return true;
}
