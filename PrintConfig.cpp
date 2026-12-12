/*
 * PrintConfig.cpp
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 */

#include "PrintConfig.h"

#include <QSettings>

// Only the generic Configuration::Object is needed (see ClassroomGuardConfig.cpp for why
// VeyonConfiguration.h is not included).
#include "Configuration/Object.h"
#include "VeyonCore.h"

namespace
{

Configuration::Object& veyonConfig()
{
	return reinterpret_cast<Configuration::Object&>(VeyonCore::config());
}

const QString kGroup = QStringLiteral("ClassroomPrint");

QSettings userSettings()
{
	return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("ClassroomPrint"),
	                 QStringLiteral("Master"));
}

} // namespace

namespace PrintConfig
{

bool getBool(const char* key, bool defaultValue)
{
	return veyonConfig().value(QString::fromLatin1(key), kGroup, defaultValue).toBool();
}

int getInt(const char* key, int defaultValue)
{
	bool ok = false;
	const int v = veyonConfig().value(QString::fromLatin1(key), kGroup, defaultValue).toInt(&ok);
	return ok ? v : defaultValue;
}

QString getString(const char* key, const QString& defaultValue)
{
	return veyonConfig().value(QString::fromLatin1(key), kGroup, defaultValue).toString();
}

void setBool(const char* key, bool value) { veyonConfig().setValue(QString::fromLatin1(key), value, kGroup); }
void setInt(const char* key, int value) { veyonConfig().setValue(QString::fromLatin1(key), value, kGroup); }
void setString(const char* key, const QString& value) { veyonConfig().setValue(QString::fromLatin1(key), value, kGroup); }

QVariant userValue(const char* key, const QVariant& defaultValue)
{
	QSettings s = userSettings();
	return s.value(QString::fromLatin1(key), defaultValue);
}

void setUserValue(const char* key, const QVariant& value)
{
	QSettings s = userSettings();
	s.setValue(QString::fromLatin1(key), value);
}

} // namespace PrintConfig
