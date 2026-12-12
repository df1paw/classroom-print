/*
 * PrintJobStore.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintJobStore.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#ifdef Q_OS_WIN
#include "PrintCapture.h"
#endif

namespace PrintJobStore
{

QVariantMap Job::toMap() const
{
	QVariantMap m;
	m.insert(QStringLiteral("id"), id);
	m.insert(QStringLiteral("user"), user);
	m.insert(QStringLiteral("document"), document);
	m.insert(QStringLiteral("pages"), pages);
	m.insert(QStringLiteral("bytes"), bytes);
	m.insert(QStringLiteral("received"), received);
	return m;
}

QString directory()
{
#ifdef Q_OS_WIN
	return QString::fromStdWString(PrintCapture::defaultStoreDirectory());
#else
	// not a Windows computer: only for the tests of the job store
	return qEnvironmentVariable("CLASSROOMPRINT_TEST_STORE");
#endif
}

bool isValidId(const QString& id)
{
	static const QRegularExpression pattern(QStringLiteral("\\Ajob-[0-9a-f]{16}-[0-9]{1,12}\\z"));
	return pattern.match(id).hasMatch();
}

bool find(const QString& id, Job& job)
{
	if (!isValidId(id))
		return false;
	const QString base = directory() + QLatin1Char('/') + id;
	QFile json(base + QStringLiteral(".json"));
	if (!QFile::exists(base + QStringLiteral(".pdf")) || !json.open(QIODevice::ReadOnly))
		return false;
	const QJsonObject o = QJsonDocument::fromJson(json.readAll()).object();
	job.id = id;
	job.user = o.value(QStringLiteral("user")).toString();
	job.document = o.value(QStringLiteral("document")).toString();
	job.pages = o.value(QStringLiteral("pages")).toInt();
	job.bytes = QFileInfo(base + QStringLiteral(".pdf")).size();
	job.received = qint64(o.value(QStringLiteral("received")).toDouble());
	return true;
}

QList<Job> list()
{
	QList<Job> jobs;
	const QDir dir(directory());
	const QStringList files = dir.entryList({ QStringLiteral("job-*.json") }, QDir::Files, QDir::Name);
	for (const QString& file : files)
	{
		Job job;
		if (find(file.left(file.size() - 5), job))
			jobs.append(job);
	}
	return jobs;
}

bool readChunk(const QString& id, qint64 offset, int length, QByteArray& data, qint64& total)
{
	if (!isValidId(id) || offset < 0 || length <= 0)
		return false;
	QFile file(directory() + QLatin1Char('/') + id + QStringLiteral(".pdf"));
	if (!file.open(QIODevice::ReadOnly))
		return false;
	total = file.size();
	if (offset > total || !file.seek(offset))
		return false;
	data = file.read(length);
	return true;
}

bool remove(const QString& id)
{
	if (!isValidId(id))
		return false;
	const QString base = directory() + QLatin1Char('/') + id;
	const QString pdf = base + QStringLiteral(".pdf");
	const bool existed = QFile::exists(pdf);
	const bool removed = existed && QFile::remove(pdf);
	QFile::remove(base + QStringLiteral(".json"));
	return removed;
}

} // namespace PrintJobStore
