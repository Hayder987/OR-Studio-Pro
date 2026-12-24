#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace orstudio {

struct EffectParamSpec {
    QString key;
    QString label;
    double minVal = 0.0;
    double maxVal = 1.0;
    double defaultVal = 0.0;
    double step = 0.01;
    QString unit;
    QVariantMap toVariantMap() const;
};

struct EffectSpec {
    QString id;
    QString name;
    QString category; // "Blur", "Light", "Stylize", "Distort", "Color"
    QString description;
    QList<EffectParamSpec> params;
    QVariantMap toVariantMap() const;
};

struct TransitionSpec {
    QString id;
    QString name;
    QString category; // "Dissolve", "Dip", "Push", "Slide", "Wipe", "Iris", "Zoom", "Stylize"
    QString description;
    double defaultDurationSec = 1.0;
    QString xfadeName;
    QVariantMap toVariantMap() const;
};

class EffectRegistry : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList effects READ listEffectsVariant CONSTANT)
    Q_PROPERTY(QVariantList transitions READ listTransitionsVariant CONSTANT)

public:
    explicit EffectRegistry(QObject* parent = nullptr);

    const QList<EffectSpec>& effectSpecs() const { return m_effects; }
    const QList<TransitionSpec>& transitionSpecs() const { return m_transitions; }

    Q_INVOKABLE QVariantList listEffectsVariant() const;
    Q_INVOKABLE QVariantList listTransitionsVariant() const;
    Q_INVOKABLE QVariantMap effectSpecById(const QString& id) const;
    Q_INVOKABLE QVariantMap transitionSpecById(const QString& id) const;
    Q_INVOKABLE QVariantMap defaultEffectInstanceVariant(const QString& id) const;
    static QJsonObject defaultEffectInstance(const QString& id);

    // Converts an ordered clip effect stack into FFmpeg filter expressions.
    // Pass a unique prefix when embedding inside a multi-clip filter_complex graph.
    static QStringList buildFfmpegVideoFilters(const QJsonArray& effects,
                                               const QString& uniquePrefix = QStringLiteral("fx"));
    // Converts an ordered clip effect stack into a safe single-chain filter string (for -vf preview).
    static QString buildFfmpegVideoFilterChain(const QJsonArray& effects,
                                               const QString& uniquePrefix = QStringLiteral("pv"));
    // Maps transition id to verified FFmpeg 9.x xfade transition name.
    static QString ffmpegXfadeName(const QString& transitionId);
    // Returns true if transition requires custom pre/post styling (e.g., spin, flip, rgb split, color fade).
    static QString transitionCustomKind(const QString& transitionId);

private:
    void registerDefaults();
    QList<EffectSpec> m_effects;
    QList<TransitionSpec> m_transitions;
};

} // namespace orstudio
