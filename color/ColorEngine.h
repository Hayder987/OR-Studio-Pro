#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <array>
#include <vector>

namespace orstudio {

struct CubeLut3D {
    QString title;
    int size = 0; // e.g., 17 or 33
    std::array<float, 3> domainMin{0.0f, 0.0f, 0.0f};
    std::array<float, 3> domainMax{1.0f, 1.0f, 1.0f};
    std::vector<float> rgb; // size^3 * 3 floats, R fastest, then G, then B

    bool isValid() const {
        return size >= 2 && static_cast<int>(rgb.size()) == size * size * size * 3;
    }
    std::array<float, 3> sampleTrilinear(float r, float g, float b) const;
};

struct ExtendedColorParams {
    float exposure = 0.0f;
    float contrast = 1.0f;
    float highlights = 0.0f;
    float shadows = 0.0f;
    float whites = 0.0f;
    float blacks = 0.0f;
    float temperature = 0.0f;
    float tint = 0.0f;
    float saturation = 1.0f;
    float vibrance = 0.0f;
    float liftR = 0.0f, liftG = 0.0f, liftB = 0.0f;
    float gammaR = 0.0f, gammaG = 0.0f, gammaB = 0.0f;
    float gainR = 0.0f, gainG = 0.0f, gainB = 0.0f;
    float opacity = 1.0f;

    bool isIdentity() const;
};

class ColorEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList presetLuts READ presetLutsVariant CONSTANT)

public:
    explicit ColorEngine(QObject* parent = nullptr);

    static CubeLut3D parseCubeFile(const QString& filePath, QString* errorOut = nullptr);
    static CubeLut3D parseCubeText(const QString& text, QString* errorOut = nullptr);
    static bool saveCubeFile(const QString& filePath, const CubeLut3D& lut, QString* errorOut = nullptr);
    static CubeLut3D generatePresetLut(const QString& presetId, int size = 17);

    static QImage applyGradeAndLutCpu(const QImage& input, const ExtendedColorParams& params,
                                      const CubeLut3D* lut = nullptr);
    static QVariantMap computeScopes(const QImage& input);

    Q_INVOKABLE QVariantList presetLutsVariant() const;
    Q_INVOKABLE QString exportPresetLut(const QString& presetId, const QString& destPath = QString());
    Q_INVOKABLE bool validateCubeFile(const QString& filePath);
    Q_INVOKABLE QVariantMap computeScopesFromFile(const QString& imagePath);
    Q_INVOKABLE QVariantMap extractLutMeta(const QString& filePath);
};

} // namespace orstudio
