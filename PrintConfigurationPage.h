/*
 * PrintConfigurationPage.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * The "Classroom Print" page of the Veyon Configurator.
 */

#pragma once

#include <functional>
#include <vector>

#include "ConfigurationPage.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLayout;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;

class PrintConfigurationPage : public ConfigurationPage
{
	Q_OBJECT
public:
	explicit PrintConfigurationPage(QWidget* parent = nullptr);

	void resetWidgets() override;
	void connectWidgetsToProperties() override;
	void applyConfiguration() override;

protected:
	void showEvent(QShowEvent* event) override;

private:
	QCheckBox* addCheck(QLayout* layout, const QString& text, const char* key, bool defaultValue);
	QLineEdit* addLine(QLayout* layout, const QString& label, const QString& placeholder, const char* key);
	QComboBox* addMode(QLayout* layout, const QString& label, const char* key);
	QSpinBox* addSpin(QLayout* layout, const QString& label, const QString& suffix, const char* key,
	                  int minimum, int maximum, int defaultValue);

	void changed();
	void updateEnabled();
	void refreshLog();
	void runLocal(bool install);

	std::vector<std::function<void()>> m_loaders;
	QCheckBox* m_showNotice = nullptr;
	QSpinBox* m_noticeSeconds = nullptr;
	QCheckBox* m_history = nullptr;
	QCheckBox* m_historyNames = nullptr;
	QLabel* m_state = nullptr;
	QPlainTextEdit* m_log = nullptr;
};
