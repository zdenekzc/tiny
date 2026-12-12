#include <qpa/qplatformintegrationplugin.h>
#include "qtoaruintegration.h"

QT_BEGIN_NAMESPACE

class QToaruIntegrationPlugin : public QPlatformIntegrationPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QPlatformIntegrationFactoryInterface_iid FILE "toaru.json")
public:
    QPlatformIntegration *create(const QString &key, const QStringList &paramList) override;
};

QPlatformIntegration *QToaruIntegrationPlugin::create(const QString &key,
                                                      const QStringList &paramList)
{
    if (!key.compare(QLatin1String("toaru"), Qt::CaseInsensitive))
        return new QToaruIntegration(paramList);
    return nullptr;
}

QT_END_NAMESPACE

#include "main.moc"
