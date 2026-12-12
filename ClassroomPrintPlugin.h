/*
 * ClassroomPrintPlugin.h
 * (c) by Andreas Weller - https://www.andreas-weller.de/
 * GPL-2.0-or-later
 *
 * Classroom Print - third-party Veyon plugin, not part of the official Veyon distribution.
 * Virtual printer on the student computers: print jobs are caught as PDF and held for the
 * teacher (Master), who can preview them and send them to a real printer or discard them.
 * The teacher can also make the virtual printer the default printer of the students.
 *
 * Three roles in one DLL (as with every Veyon plugin):
 *   Master  - features in the toolbar, the print window (PrintDialog), PrintJobManager
 *   Service - (veyon-server.exe) sets up the printer, receives the jobs (PrintCapture), answers
 *             the Master (PrintJobStore), tells the Worker what to show / enforce
 *   Worker  - (veyon-worker.exe, student's session) notices, default printer
 */

#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>

#include "ConfigurationPagePluginInterface.h"
#include "VeyonCompat.h"

class PrintDialog;
class PrintJobManager;

class ClassroomPrintPlugin : public QObject, public FeatureProviderInterface, public PluginInterface,
                             public ConfigurationPagePluginInterface
{
	Q_OBJECT
	Q_PLUGIN_METADATA(IID "io.veyon.Veyon.Plugins.ClassroomPrint")
	Q_INTERFACES(PluginInterface FeatureProviderInterface ConfigurationPagePluginInterface)
public:
	explicit ClassroomPrintPlugin(QObject* parent = nullptr);
	~ClassroomPrintPlugin() override;

	Plugin::Uid uid() const override
	{
		return Plugin::Uid{ QStringLiteral("7e0c4b2a-5d91-4f38-a6c3-18b9d2e7f405") };
	}

	QVersionNumber version() const override { return QVersionNumber(1, 0); }
	QString name() const override { return QStringLiteral("ClassroomPrint"); }
	QString description() const override
	{
		return tr("Classroom Print: virtual printer on student computers, print jobs are held for the teacher");
	}
	QString vendor() const override { return QStringLiteral("Andreas Weller"); }
	QString copyright() const override
	{
		return QStringLiteral("(c) by Andreas Weller, https://www.andreas-weller.de/");
	}

	const FeatureList& featureList() const override { return m_features; }

	// Master
	bool controlFeature(Feature::Uid featureUid, Operation operation, const QVariantMap& arguments,
	                    const ComputerControlInterfaceList& computerControlInterfaces) override;
	bool handleFeatureMessage(ComputerControlInterface::Pointer computerControlInterface,
	                          const FeatureMessage& message) override;

	// Service
	bool handleFeatureMessage(VeyonServerInterface& server, const MessageContext& messageContext,
	                          const FeatureMessage& message) override;
	bool isFeatureActive(VeyonServerInterface& server, Feature::Uid featureUid) const override;

	// Worker
	bool handleFeatureMessage(VeyonWorkerInterface& worker, const FeatureMessage& message) override;

	ConfigurationPage* createConfigurationPage() override;

private Q_SLOTS:
	void onStartup();

private:
	bool isOwnFeature(Feature::Uid featureUid) const;
	void setForceDefault(bool on);
	void sendApplyDefault(bool on);
	void notifyStudent(int command, const QString& document);

	FeatureList m_features;

	// Master
	PrintJobManager* m_manager = nullptr;
	QPointer<PrintDialog> m_dialog;

	// Service
	VeyonServerInterface* m_server = nullptr;
	bool m_captureStarted = false;
	bool m_forceDefault = false;
	QTimer* m_forceTimer = nullptr;

	// Worker
	QTimer* m_enforceTimer = nullptr;
};
