/*
 * PrintJobManager.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Master side: asks the student computers for their print jobs, fetches the PDFs piece by piece
 * when they are needed (preview, print), reports the decision (printed / discarded) back and
 * keeps the history of the session.
 */

#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include "VeyonCompat.h"

class PrintJobManager : public QObject
{
	Q_OBJECT
public:
	enum class State
	{
		Waiting,    // known, PDF not fetched
		Fetching,   // PDF is being transferred
		Ready,      // PDF is here
		Releasing   // decision sent, waits until the student computer has removed the job
	};

	struct Job
	{
		QString key;        // computer + job id, unique in the Master
		QString id;         // id on the student computer
		QPointer<ComputerControlInterface> controlInterface;
		QString computer;
		QString student;
		QString document;
		int pages = 0;
		qint64 bytes = 0;
		qint64 received = 0;
		State state = State::Waiting;
		QByteArray data;
		qint64 lastProgress = 0;   // ms since epoch
	};

	struct HistoryEntry
	{
		QDateTime time;
		QString computer;
		QString student;
		QString document;
		int pages = 0;
		int outcome = 0;   // PrintProtocol::Outcome
		QString printer;
	};

	// featureUid: the UID the requests are sent with (replies carry it back).
	PrintJobManager(Feature::Uid featureUid, QObject* parent = nullptr);

	// The computers to ask. Adds to what is there; computers that disappear are skipped.
	void addInterfaces(const ComputerControlInterfaceList& interfaces);

	// A reply of a student computer (routed here by the plugin).
	void handleReply(ComputerControlInterface::Pointer controlInterface, const FeatureMessage& message);

	// Jobs the teacher can act on (not those that are already being released), oldest first.
	QList<Job> jobs() const;
	const Job* job(const QString& key) const;
	QList<HistoryEntry> history() const { return m_history; }

	// Starts the transfer of the PDF (no effect if it is there or on its way).
	void fetch(const QString& key);
	// Reports the decision and removes the job from the list.
	void release(const QString& key, int outcome, const QString& printerName);

	// Sends the same message to all known computers (default printer on / off).
	void sendToAll(int command, const QVariantMap& arguments = QVariantMap());
	int forceActiveCount() const;
	int computerCount() const;

	void setPollSeconds(int seconds);

Q_SIGNALS:
	void jobsChanged();
	void jobAdded(const QString& key);
	void jobReady(const QString& key);
	void fetchFailed(const QString& key, const QString& error);
	void historyChanged();

private:
	void poll();
	void requestChunk(const Job& job, qint64 offset);
	static QString interfaceKey(const ComputerControlInterface* controlInterface);
	void appendHistoryFile(const HistoryEntry& entry);

	Feature::Uid m_featureUid;
	QList<QPointer<ComputerControlInterface>> m_interfaces;
	QMap<QString, Job> m_jobs;
	QMap<QString, bool> m_forceActive;   // per computer
	QList<HistoryEntry> m_history;
	QTimer m_timer;
};
