/*
 * PrintJobStore.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Server side: the jobs PrintCapture has stored (job-....pdf + job-....json) as the Master
 * sees them. The job ids come from the network and are checked against the file name scheme
 * before they touch the file system.
 */

#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QVariantMap>

namespace PrintJobStore
{

struct Job
{
	QString id;
	QString user;
	QString document;
	int pages = 0;
	qint64 bytes = 0;
	qint64 received = 0;   // seconds since 1970

	QVariantMap toMap() const;
};

// Uses the store directory of PrintCapture (%ProgramData%\ClassroomPrint\jobs).
QString directory();

QList<Job> list();
bool find(const QString& id, Job& job);

// Reads up to `length` bytes of the PDF from `offset`; `total` is the size of the whole file.
bool readChunk(const QString& id, qint64 offset, int length, QByteArray& data, qint64& total);

// Deletes PDF and description.
bool remove(const QString& id);

bool isValidId(const QString& id);

} // namespace PrintJobStore
