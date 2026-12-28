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

struct Keyframe {
    double time = 0.0;
    double value = 0.0;
    EasingType easing = EasingType::EasyEase;
    double c1x = 0.42;
    double c1y = 0.0;
    double c2x = 0.58;
    double c2y = 1.0;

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

    QJsonObject toJson() const;
    static PropertyTrack fromJson(const QJsonObject &obj, double fallbackBase = 0.0);
};

struct BeatMarker {
    double time = 0.0;
    double strength = 1.0;

    QJsonObject toJson() const;
    static BeatMarker fromJson(const QJsonObject &obj);
};

struct ChromaKeyEffect {
    bool enabled = false;
    QColor color = QColor(0, 210, 80);
    double tolerance = 0.28;
    double softness = 0.12;

    QJsonObject toJson() const;
    static ChromaKeyEffect fromJson(const QJsonObject &obj);
};

struct DropShadowEffect {
    bool enabled = false;
    QColor color = QColor(0, 0, 0, 180);
    double offsetX = 0.0;
    double offsetY = 10.0;
    double blur = 18.0;

    QJsonObject toJson() const;
    static DropShadowEffect fromJson(const QJsonObject &obj);
};

struct MaskSettings {
    MaskShape shape = MaskShape::None;
    double x = 0.0;       // 0..1 normalized relative to layer
    double y = 0.0;
    double w = 1.0;
    double h = 1.0;
    double feather = 0.0;
    bool inverted = false;

    QJsonObject toJson() const;
    static MaskSettings fromJson(const QJsonObject &obj);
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
    MaskSettings mask;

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
