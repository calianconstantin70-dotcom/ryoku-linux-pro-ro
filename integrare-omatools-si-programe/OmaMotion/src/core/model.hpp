#pragma once

#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QVector>

namespace omamotion {

enum class LayerType {
    Video,
    Image,
    Text,
    Shape,
    Effect,
    Audio
};

enum class BlendMode {
    Normal,
    Add,
    Screen,
    Multiply,
    Overlay
};

enum class EasingType {
    Linear,
    EaseIn,
    EaseOut,
    EasyEase,
    CubicBezier
};

enum class TextPreset {
    None,
    BeatPop,
    Glitch,
    NeonGlow,
    Typewriter,
    SlideZoom,
    BlurReveal
};

enum class ShapeKind {
    Rectangle,
    RoundedRect,
    Ellipse,
    Triangle,
    Line,
    Ring
};

enum class MaskShape {
    None,
    Rectangle,
    Ellipse,
    RoundedRect
};

enum class PropId {
    PosX,
    PosY,
    ScaleX,
    ScaleY,
    Rotation,
    Opacity,
    Blur,
    Glow,
    Contrast,
    Saturation,
    Brightness
};

enum class LayerFlag {
    Visible,
    Locked,
    Solo
};

struct Keyframe {
    double time = 0.0;
    double value = 0.0;
    EasingType easing = EasingType::EasyEase;
    double c1x = 0.42;
    double c1y = 0.0;
    double c2x = 0.58;
    double c2y = 1.0;

    bool operator==(const Keyframe &o) const = default;
    QJsonObject toJson() const;
    static Keyframe fromJson(const QJsonObject &obj);
};

struct PropertyTrack {
    double baseValue = 0.0;
    QVector<Keyframe> keys;

    bool isAnimated() const { return !keys.isEmpty(); }
    double evaluate(double t) const;
    void setKeyframe(double t, double value, EasingType easing = EasingType::EasyEase);
    bool removeKeyframeAt(double t, double tolerance = 0.04);
    int findKeyframeIndexAt(double t, double tolerance = 0.04) const;
    void sortKeys();
    void clear();

    bool operator==(const PropertyTrack &o) const = default;
    QJsonObject toJson() const;
    static PropertyTrack fromJson(const QJsonObject &obj, double fallbackBase = 0.0);
};

struct BeatMarker {
    double time = 0.0;
    double strength = 1.0;

    bool operator==(const BeatMarker &o) const = default;
    QJsonObject toJson() const;
    static BeatMarker fromJson(const QJsonObject &obj);
};

struct ChromaKeyEffect {
    bool enabled = false;
    QColor color = QColor(0, 210, 80);
    double tolerance = 0.28;
    double softness = 0.12;

    bool operator==(const ChromaKeyEffect &o) const = default;
    QJsonObject toJson() const;
    static ChromaKeyEffect fromJson(const QJsonObject &obj);
};

struct DropShadowEffect {
    bool enabled = false;
    QColor color = QColor(0, 0, 0, 180);
    double offsetX = 0.0;
    double offsetY = 10.0;
    double blur = 18.0;

    bool operator==(const DropShadowEffect &o) const = default;
    QJsonObject toJson() const;
    static DropShadowEffect fromJson(const QJsonObject &obj);
};

struct ChromaticAberrationEffect {
    bool enabled = false;
    double offsetX = 4.0;
    double offsetY = 1.0;

    bool operator==(const ChromaticAberrationEffect &o) const = default;
    QJsonObject toJson() const;
    static ChromaticAberrationEffect fromJson(const QJsonObject &obj);
};

struct FilmGrainEffect {
    bool enabled = false;
    double strength = 18.0; // 0..100
    double size = 1.5;      // 1..5 px

    bool operator==(const FilmGrainEffect &o) const = default;
    QJsonObject toJson() const;
    static FilmGrainEffect fromJson(const QJsonObject &obj);
};

struct VignetteEffect {
    bool enabled = false;
    double intensity = 45.0; // 0..100
    double softness = 55.0;  // 5..100
    QColor tint = QColor(QStringLiteral("#05070B"));

    bool operator==(const VignetteEffect &o) const = default;
    QJsonObject toJson() const;
    static VignetteEffect fromJson(const QJsonObject &obj);
};

struct MotionBlurEffect {
    bool enabled = false;
    double angle = 0.0;     // degrees -180..180
    double distance = 12.0; // 0..64 px

    bool operator==(const MotionBlurEffect &o) const = default;
    QJsonObject toJson() const;
    static MotionBlurEffect fromJson(const QJsonObject &obj);
};

struct HalationGlowEffect {
    bool enabled = false;
    double threshold = 0.62; // 0..1 luma cutoff
    double radius = 14.0;    // 2..48 px
    double intensity = 55.0; // 0..200 (%)
    QColor tint = QColor(QStringLiteral("#FF7A45"));

    bool operator==(const HalationGlowEffect &o) const = default;
    QJsonObject toJson() const;
    static HalationGlowEffect fromJson(const QJsonObject &obj);
};

struct DuotoneGradeEffect {
    bool enabled = false;
    QColor shadows = QColor(QStringLiteral("#0B1628"));
    QColor highlights = QColor(QStringLiteral("#22C55E"));
    double mix = 35.0; // 0..100 (%)

    bool operator==(const DuotoneGradeEffect &o) const = default;
    QJsonObject toJson() const;
    static DuotoneGradeEffect fromJson(const QJsonObject &obj);
};

struct MaskSettings {
    MaskShape shape = MaskShape::None;
    double x = 0.0;       // 0..1 normalized relative to layer
    double y = 0.0;
    double w = 1.0;
    double h = 1.0;
    double feather = 0.0;
    bool inverted = false;

    bool operator==(const MaskSettings &o) const = default;
    QJsonObject toJson() const;
    static MaskSettings fromJson(const QJsonObject &obj);
};

struct LayerEffects {
    ChromaKeyEffect chromaKey;
    DropShadowEffect dropShadow;
    ChromaticAberrationEffect chromaticAberration;
    FilmGrainEffect filmGrain;
    VignetteEffect vignette;
    MotionBlurEffect motionBlur;
    HalationGlowEffect halationGlow;
    DuotoneGradeEffect duotoneGrade;
    MaskSettings mask;
    bool removeBackground = false;
    double bgRemovalTolerance = 0.22;

    int activeCount() const;
    bool operator==(const LayerEffects &o) const = default;
};

struct CompSettings {
    QString name;
    int width = 1920;
    int height = 1080;
    int fps = 60;
    double duration = 10.0;
    QColor backgroundColor = QColor(QStringLiteral("#0B0E13"));

    bool operator==(const CompSettings &o) const = default;
};

struct Layer {
    QString id;
    QString name;
    LayerType type = LayerType::Text;
    bool visible = true;
    bool locked = false;
    bool solo = false;
    double startTime = 0.0;
    double duration = 5.0;
    double mediaOffset = 0.0;

    // Proprietăți animabile prin keyframe-uri
    PropertyTrack posX;
    PropertyTrack posY;
    PropertyTrack scaleX;
    PropertyTrack scaleY;
    PropertyTrack rotation;
    PropertyTrack opacity;
    PropertyTrack blur;
    PropertyTrack glow;
    PropertyTrack contrast;
    PropertyTrack saturation;
    PropertyTrack brightness;

    double anchorX = 0.5; // 0..1
    double anchorY = 0.5; // 0..1
    BlendMode blendMode = BlendMode::Normal;
    QColor labelColor = QColor(QStringLiteral("#22c55e"));

    // Media (Image / Video / Audio)
    QString mediaPath;
    bool removeBackground = false;
    double bgRemovalTolerance = 0.22;
    double volume = 1.0;
    QVector<float> audioWaveform; // normalized 0..1 bins for timeline preview

    // Text
    QString text = QStringLiteral("OMA MOTION");
    QString fontFamily = QStringLiteral("Inter");
    int fontSize = 76;
    bool fontBold = true;
    double letterSpacing = 4.0;
    QColor textColor = QColor(QStringLiteral("#E7EDF7"));
    QColor glowColor = QColor(QStringLiteral("#22c55e"));
    TextPreset textPreset = TextPreset::None;

    // Shape
    ShapeKind shapeKind = ShapeKind::RoundedRect;
    double shapeWidth = 420.0;
    double shapeHeight = 180.0;
    double cornerRadius = 20.0;
    QColor fillColor = QColor(QStringLiteral("#171E2A"));
    QColor strokeColor = QColor(QStringLiteral("#22c55e"));
    double strokeWidth = 3.0;
    bool hasFill = true;

    // Efecte & Masca
    ChromaKeyEffect chromaKey;
    DropShadowEffect dropShadow;
    ChromaticAberrationEffect chromaticAberration;
    FilmGrainEffect filmGrain;
    VignetteEffect vignette;
    MotionBlurEffect motionBlur;
    HalationGlowEffect halationGlow;
    DuotoneGradeEffect duotoneGrade;
    MaskSettings mask;

    LayerEffects effectsSnapshot() const;
    void applyEffectsSnapshot(const LayerEffects &fx);

    PropertyTrack &track(PropId prop);
    const PropertyTrack &track(PropId prop) const;
    double eval(PropId prop, double t) const;
    bool isActiveAt(double t) const;
    double localTime(double t) const;
    QVector<double> allKeyframeTimes() const;

    static Layer createDefault(LayerType type, const QString &name, double compW, double compH);

    QJsonObject toJson() const;
    static Layer fromJson(const QJsonObject &obj);
};

struct MotionProject {
    QString name = QStringLiteral("Proiect OmaMotion");
    int width = 1920;
    int height = 1080;
    int fps = 60;
    double duration = 10.0;
    QColor backgroundColor = QColor(QStringLiteral("#0B0E13"));
    QVector<Layer> layers; // index 0 = top-most (drawn last)
    QVector<BeatMarker> beatMarkers;
    double bpm = 0.0;

    Layer *findLayer(const QString &id);
    const Layer *findLayer(const QString &id) const;
    int indexOfLayer(const QString &id) const;
    CompSettings compSettings() const;
    void applyCompSettings(const CompSettings &cs);

    QJsonObject toJson() const;
    static MotionProject fromJson(const QJsonObject &obj);

    bool saveToFile(const QString &path, QString *errOut = nullptr) const;
    bool loadFromFile(const QString &path, QString *errOut = nullptr);

    static MotionProject createBlank(int w = 1920, int h = 1080, int fps = 60, double duration = 10.0);
    static MotionProject createDemoTrailer();
};

double evaluateEasing(double u, EasingType type,
                      double c1x = 0.42, double c1y = 0.0,
                      double c2x = 0.58, double c2y = 1.0);

QString layerTypeLabel(LayerType t);
QString blendModeLabel(BlendMode m);
QString easingLabel(EasingType e);
QString textPresetLabel(TextPreset p);
QString propLabel(PropId p);
QColor defaultLabelColor(LayerType t);

} // namespace omamotion
