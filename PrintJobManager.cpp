/*
 * PrintJobManager.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintJobManager.h"

#include <QDir>
#include <QHostAddress>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

#include "ClassroomPrintProtocol.h"
#include "PrintConfig.h"

using namespace PrintProtocol;

namespace
{

// The Computer class differs between Veyon versions: 4.9 has name() and a QString host address,
// 4.11 displayName() and a QHostAddress. Overloads pick whatever the installed headers have.
template<typename C>
auto displayNameOf(const C& computer, int) -> decltype(computer.displayName()) { return computer.displayName(); }
template<typename C>
auto displayNameOf(const C& computer, long) -> decltype(computer.name()) { return computer.name(); }

QString asText(const QString& text) { return text; }
QString asText(const QHostAddress& address) { return address.toString(); }

} // namespace

PrintJobManager::PrintJobManager(Feature::Uid featureUid, QObject* parent) :
	QObject(parent),
	m_featureUid(featureUid)
{
	connect(&m_timer, &QTimer::timeout, this, [this]() { poll(); });
	setPollSeconds(PrintConfig::getInt(PrintConfig::Key::PollSeconds, 3));
}

void PrintJobManager::setPollSeconds(int seconds)
{
	m_timer.setInterval(qBound(1, seconds, 60) * 1000);
}

QString PrintJobManager::interfaceKey(const ComputerControlInterface* controlInterface)
{
	return QString::number(quintptr(controlInterface), 16);
}

void PrintJobManager::addInterfaces(const ComputerControlInterfaceList& interfaces)
{
	for (const auto& controlInterface : interfaces)
	{
		bool known = false;
		for (const auto& existing : m_interfaces)
			if (existing.data() == controlInterface.data())
				known = true;
		if (!known)
			m_interfaces.append(QPointer<ComputerControlInterface>(controlInterface.data()));
	}

	if (!m_timer.isActive())
		m_timer.start();
	poll();
}

int PrintJobManager::computerCount() const
{
	int n = 0;
	for (const auto& controlInterface : m_interfaces)
		if (controlInterface)
			++n;
	return n;
}

int PrintJobManager::forceActiveCount() const
{
	int n = 0;
	for (auto it = m_forceActive.cbegin(); it != m_forceActive.cend(); ++it)
		if (it.value())
			++n;
	return n;
}

void PrintJobManager::poll()
{
	m_interfaces.erase(std::remove_if(m_interfaces.begin(), m_interfaces.end(),
	                                  [](const QPointer<ComputerControlInterface>& p) { return p.isNull(); }),
	                   m_interfaces.end());

	for (const auto& controlInterface : m_interfaces)
		if (controlInterface->state() == ComputerControlInterface::State::Connected)
			controlInterface->sendFeatureMessage(FeatureMessage(m_featureUid, ListJobsCommand));

	// a transfer that has not moved for a while starts again at the next request
	const qint64 now = QDateTime::currentMSecsSinceEpoch();
	for (auto it = m_jobs.begin(); it != m_jobs.end(); ++it)
		if (it->state == State::Fetching && now - it->lastProgress > 20000)
		{
			it->state = State::Waiting;
			it->data.clear();
			Q_EMIT fetchFailed(it->key, tr("The student computer does not answer"));
			Q_EMIT jobsChanged();
		}
}

void PrintJobManager::handleReply(ComputerControlInterface::Pointer controlInterface, const FeatureMessage& message)
{
	if (!controlInterface)
		return;
	const QString prefix = interfaceKey(controlInterface.data());

	switch (VEYON_DECODE_COMMAND(message, Commands))
	{
	case JobListCommand:
	{
		m_forceActive[prefix] = message.argument(Argument::ForceActive).toBool();

		QString computer = displayNameOf(controlInterface->computer(), 0);
		if (computer.isEmpty())
			computer = asText(controlInterface->computer().hostAddress());

		QSet<QString> seen;
		QStringList added;
		bool changed = false;
		for (const QVariant& entry : message.argument(Argument::Jobs).toList())
		{
			const QVariantMap m = entry.toMap();
			const QString id = m.value(QStringLiteral("id")).toString();
			if (id.isEmpty())
				continue;
			const QString key = prefix + QLatin1Char('|') + id;
			seen.insert(key);
			if (m_jobs.contains(key))
				continue;

			Job job;
			job.key = key;
			job.id = id;
			job.controlInterface = controlInterface.data();
			job.computer = computer;
			job.student = !controlInterface->userFullName().isEmpty() ? controlInterface->userFullName()
			              : !controlInterface->userLoginName().isEmpty() ? controlInterface->userLoginName()
			                                                              : m.value(QStringLiteral("user")).toString();
			job.document = m.value(QStringLiteral("document")).toString();
			job.pages = m.value(QStringLiteral("pages")).toInt();
			job.bytes = m.value(QStringLiteral("bytes")).toLongLong();
			job.received = m.value(QStringLiteral("received")).toLongLong();
			m_jobs.insert(key, job);
			added.append(key);
			changed = true;
		}

		// gone on the student computer (released, expired, deleted): gone here as well
		for (auto it = m_jobs.begin(); it != m_jobs.end();)
		{
			if (it.key().startsWith(prefix + QLatin1Char('|')) && !seen.contains(it.key()))
			{
				it = m_jobs.erase(it);
				changed = true;
			}
			else
				++it;
		}

		if (changed)
			Q_EMIT jobsChanged();
		for (const QString& key : added)
			Q_EMIT jobAdded(key);
		break;
	}

	case ChunkCommand:
	{
		const QString key = prefix + QLatin1Char('|') + message.argument(Argument::JobId).toString();
		auto it = m_jobs.find(key);
		if (it == m_jobs.end() || it->state != State::Fetching)
			break;

		if (message.hasArgument(Argument::Error))
		{
			it->state = State::Waiting;
			it->data.clear();
			Q_EMIT fetchFailed(key, message.argument(Argument::Error).toString());
			Q_EMIT jobsChanged();
			break;
		}

		const qint64 offset = message.argument(Argument::Offset).toLongLong();
		const qint64 total = message.argument(Argument::Total).toLongLong();
		const QByteArray piece = message.argument(Argument::Data).toByteArray();
		if (offset != it->data.size())
			break;   // an old answer

		it->data.append(piece);
		it->lastProgress = QDateTime::currentMSecsSinceEpoch();
		if (it->data.size() >= total)
		{
			it->state = State::Ready;
			it->bytes = it->data.size();
			Q_EMIT jobReady(key);
			Q_EMIT jobsChanged();
		}
		else if (piece.isEmpty())
		{
			it->state = State::Waiting;
			it->data.clear();
			Q_EMIT fetchFailed(key, tr("The transfer was interrupted"));
			Q_EMIT jobsChanged();
		}
		else
			requestChunk(*it, it->data.size());
		break;
	}

	default:
		break;
	}
}

QList<PrintJobManager::Job> PrintJobManager::jobs() const
{
	QList<Job> list;
	for (const Job& job : m_jobs)
		if (job.state != State::Releasing)
			list.append(job);
	std::sort(list.begin(), list.end(), [](const Job& a, const Job& b) {
		return a.received != b.received ? a.received < b.received : a.key < b.key;
	});
	return list;
}

const PrintJobManager::Job* PrintJobManager::job(const QString& key) const
{
	const auto it = m_jobs.constFind(key);
	return it == m_jobs.constEnd() ? nullptr : &it.value();
}

void PrintJobManager::requestChunk(const Job& job, qint64 offset)
{
	if (!job.controlInterface)
		return;
	FeatureMessage message(m_featureUid, GetChunkCommand);
	message.addArgument(Argument::JobId, job.id);
	message.addArgument(Argument::Offset, qlonglong(offset));
	job.controlInterface->sendFeatureMessage(message);
}

void PrintJobManager::fetch(const QString& key)
{
	auto it = m_jobs.find(key);
	if (it == m_jobs.end() || it->state != State::Waiting)
		return;
	it->state = State::Fetching;
	it->data.clear();
	it->lastProgress = QDateTime::currentMSecsSinceEpoch();
	requestChunk(*it, 0);
	Q_EMIT jobsChanged();
}

void PrintJobManager::release(const QString& key, int outcome, const QString& printerName)
{
	auto it = m_jobs.find(key);
	if (it == m_jobs.end() || it->state == State::Releasing)
		return;

	if (it->controlInterface)
	{
		FeatureMessage message(m_featureUid, ReleaseJobCommand);
		message.addArgument(Argument::JobId, it->id);
		message.addArgument(Argument::Outcome, outcome);
		message.addArgument(Argument::Document, it->document);
		message.addArgument(Argument::ShowNotice, true);
		it->controlInterface->sendFeatureMessage(message);
	}

	HistoryEntry entry;
	entry.time = QDateTime::currentDateTime();
	entry.computer = it->computer;
	entry.student = it->student;
	entry.document = it->document;
	entry.pages = it->pages;
	entry.outcome = outcome;
	entry.printer = printerName;
	m_history.prepend(entry);
	appendHistoryFile(entry);

	// stays in the map (hidden) until the student computer no longer lists it, so a list that is
	// already on its way cannot bring the job back
	it->state = State::Releasing;
	it->data.clear();
	Q_EMIT jobsChanged();
	Q_EMIT historyChanged();
}

void PrintJobManager::sendToAll(int command, const QVariantMap& arguments)
{
	for (const auto& controlInterface : m_interfaces)
	{
		if (!controlInterface || controlInterface->state() != ComputerControlInterface::State::Connected)
			continue;
		FeatureMessage message(m_featureUid, static_cast<Commands>(command));
		for (auto it = arguments.cbegin(); it != arguments.cend(); ++it)
			message.addArgument(it.key().toInt(), it.value());
		controlInterface->sendFeatureMessage(message);
	}
	// the state comes back with the next list; look it up quickly
	QTimer::singleShot(800, this, [this]() { poll(); });
}

void PrintJobManager::appendHistoryFile(const HistoryEntry& entry)
{
	if (!PrintConfig::getBool(PrintConfig::Key::HistoryEnabled, true))
		return;

	const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
	                        + QStringLiteral("/ClassroomPrint");
	QDir().mkpath(dirPath);
	QFile file(dirPath + QStringLiteral("/history.csv"));
	const bool isNew = !file.exists() || file.size() == 0;
	if (!file.open(QIODevice::Append | QIODevice::Text))
		return;

	const auto field = [](QString text) {
		text.replace(QLatin1Char('"'), QStringLiteral("\"\""));
		return QLatin1Char('"') + text + QLatin1Char('"');
	};

	QTextStream out(&file);
	out.setEncoding(QStringConverter::Utf8);
	if (isNew)
		out << QChar(0xFEFF) << "Zeit;Computer;Schueler;Dokument;Seiten;Ergebnis;Drucker\r\n";
	const bool names = PrintConfig::getBool(PrintConfig::Key::HistoryWithNames, true);
	out << field(entry.time.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))) << ';'
	    << field(entry.computer) << ';'
	    << field(names ? entry.student : QString()) << ';'
	    << field(names ? entry.document : QString()) << ';'
	    << entry.pages << ';'
	    << field(entry.outcome == OutcomePrinted ? QStringLiteral("gedruckt") : QStringLiteral("verworfen")) << ';'
	    << field(entry.printer) << "\r\n";
}
