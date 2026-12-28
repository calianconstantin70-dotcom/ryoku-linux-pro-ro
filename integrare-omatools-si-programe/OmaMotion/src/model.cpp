#include "model.hpp"
#include "i18n.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace omamotion {

namespace {

static double cubicBezier1D(double t, double p1, double p2) {
    const double u = 1.0 - t;
    return 3.0 * u * u * t * p1 + 3.0 * u * t * t * p2 + t * t * t;
}

static double solveCubicBezier(double x, double c1x, double c1y, double c2x, double c2y) {
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;
    double lo = 0.0;
    double hi = 1.0;
    double t = x;
    for (int i = 0; i < 14; ++i) {
        t = 0.5 * (lo + hi);
        const double est = cubicBezier1D(t, c1x, c2x);
        if (est < x) lo = t;
        else hi = t;
    }
    return cubicBezier1D(t, c1y, c2y);
}

static QString makeId() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces).left(12);
}

static QString colorToStr(const QColor &c) {
    return c.name(QColor::HexArgb);
}

static QColor colorFromStr(const QString &s, const QColor &fallback) {
    const QColor c(s);
    return c.isValid() ? c : fallback;
}

} // namespace

double evaluateEasing(double u, EasingType type,
                      double c1x, double c1y, double c2x, double c2y) {
    u = std::clamp(u, 0.0, 1.0);
    switch (type) {
    case EasingType::Linear:
        return u;
    case EasingType::EaseIn:
        return u * u * u;
    case EasingType::EaseOut: {
        const double v = 1.0 - u;
        return 1.0 - v * v * v;
    }
    case EasingType::EasyEase:
        return u * u * (3.0 - 2.0 * u);
    case EasingType::CubicBezier:
        return solveCubicBezier(u,
                                std::clamp(c1x, 0.0, 1.0), c1y,
                                std::clamp(c2x, 0.0, 1.0), c2y);
    }
    return u;
}

QJsonObject Keyframe::toJson() const {
    return QJsonObject{
        {QStringLiteral("t"), time},
        {QStringLiteral("v"), value},
        {QStringLiteral("e"), static_cast<int>(easing)},
        {QStringLiteral("c1x"), c1x},
        {QStringLiteral("c1y"), c1y},
        {QStringLiteral("c2x"), c2x},
        {QStringLiteral("c2y"), c2y},
    };
}

Keyframe Keyframe::fromJson(const QJsonObject &obj) {
    Keyframe k;
    k.time = obj.value(QStringLiteral("t")).toDouble(0.0);
    k.value = obj.value(QStringLiteral("v")).toDouble(0.0);
    k.easing = static_cast<EasingType>(std::clamp(obj.value(QStringLiteral("e")).toInt(3), 0, 4));
    k.c1x = obj.value(QStringLiteral("c1x")).toDouble(0.42);
    k.c1y = obj.value(QStringLiteral("c1y")).toDouble(0.0);
    k.c2x = obj.value(QStringLiteral("c2x")).toDouble(0.58);
    k.c2y = obj.value(QStringLiteral("c2y")).toDouble(1.0);
    return k;
}

void PropertyTrack::sortKeys() {
    std::sort(keys.begin(), keys.end(), [](const Keyframe &a, const Keyframe &b) {
        return a.time < b.time;
    });
}

double PropertyTrack::evaluate(double t) const {
    if (keys.isEmpty()) return baseValue;
    if (keys.size() == 1 || t <= keys.first().time) return keys.first().value;
    if (t >= keys.last().time) return keys.last().value;
    for (int i = 0; i + 1 < keys.size(); ++i) {
        const auto &a = keys[i];
        const auto &b = keys[i + 1];
        if (t >= a.time && t <= b.time) {
            const double span = b.time - a.time;
            if (span <= 1e-9) return b.value;
            const double u = (t - a.time) / span;
            const double eu = evaluateEasing(u, a.easing, a.c1x, a.c1y, a.c2x, a.c2y);
            return a.value + (b.value - a.value) * eu;
        }
    }
    return baseValue;
}

int PropertyTrack::findKeyframeIndexAt(double t, double tolerance) const {
    for (int i = 0; i < keys.size(); ++i) {
        if (std::abs(keys[i].time - t) <= tolerance) return i;
    }
    return -1;
}

void PropertyTrack::setKeyframe(double t, double value, EasingType easing) {
    const int idx = findKeyframeIndexAt(t, 0.03);
    if (idx >= 0) {
        keys[idx].time = t;
        keys[idx].value = value;
        keys[idx].easing = easing;
    } else {
        Keyframe k;
        k.time = std::max(0.0, t);
        k.value = value;
        k.easing = easing;
        keys.push_back(k);
    }
    sortKeys();
}

bool PropertyTrack::removeKeyframeAt(double t, double tolerance) {
    const int idx = findKeyframeIndexAt(t, tolerance);
    if (idx < 0) return false;
    keys.removeAt(idx);
    return true;
}

void PropertyTrack::clear() {
    keys.clear();
}

QJsonObject PropertyTrack::toJson() const {
    QJsonArray arr;
    for (const auto &k : keys) arr.push_back(k.toJson());
    return QJsonObject{
        {QStringLiteral("base"), baseValue},
        {QStringLiteral("keys"), arr},
    };
}

PropertyTrack PropertyTrack::fromJson(const QJsonObject &obj, double fallbackBase) {
    PropertyTrack trk;
    trk.baseValue = obj.value(QStringLiteral("base")).toDouble(fallbackBase);
    for (const auto &val : obj.value(QStringLiteral("keys")).toArray()) {
        if (val.isObject()) trk.keys.push_back(Keyframe::fromJson(val.toObject()));
    }
    trk.sortKeys();
    return trk;
}

QJsonObject BeatMarker::toJson() const {
    return QJsonObject{
        {QStringLiteral("t"), time},
        {QStringLiteral("s"), strength},
    };
}

BeatMarker BeatMarker::fromJson(const QJsonObject &obj) {
    return BeatMarker{
        obj.value(QStringLiteral("t")).toDouble(0.0),
        obj.value(QStringLiteral("s")).toDouble(1.0),
    };
}

QJsonObject ChromaKeyEffect::toJson() const {
    return QJsonObject{
        {QStringLiteral("enabled"), enabled},
        {QStringLiteral("color"), colorToStr(color)},
        {QStringLiteral("tolerance"), tolerance},
        {QStringLiteral("softness"), softness},
    };
}

ChromaKeyEffect ChromaKeyEffect::fromJson(const QJsonObject &obj) {
    ChromaKeyEffect e;
    e.enabled = obj.value(QStringLiteral("enabled")).toBool(false);
    e.color = colorFromStr(obj.value(QStringLiteral("color")).toString(), e.color);
    e.tolerance = obj.value(QStringLiteral("tolerance")).toDouble(0.28);
    e.softness = obj.value(QStringLiteral("softness")).toDouble(0.12);
    return e;
}

QJsonObject DropShadowEffect::toJson() const {
    return QJsonObject{
        {QStringLiteral("enabled"), enabled},
        {QStringLiteral("color"), colorToStr(color)},
        {QStringLiteral("offsetX"), offsetX},
        {QStringLiteral("offsetY"), offsetY},
        {QStringLiteral("blur"), blur},
    };
}

DropShadowEffect DropShadowEffect::fromJson(const QJsonObject &obj) {
    DropShadowEffect e;
    e.enabled = obj.value(QStringLiteral("enabled")).toBool(false);
    e.color = colorFromStr(obj.value(QStringLiteral("color")).toString(), e.color);
    e.offsetX = obj.value(QStringLiteral("offsetX")).toDouble(0.0);
    e.offsetY = obj.value(QStringLiteral("offsetY")).toDouble(10.0);
    e.blur = obj.value(QStringLiteral("blur")).toDouble(18.0);
    return e;
}

QJsonObject MaskSettings::toJson() const {
    return QJsonObject{
        {QStringLiteral("shape"), static_cast<int>(shape)},
        {QStringLiteral("x"), x},
        {QStringLiteral("y"), y},
        {QStringLiteral("w"), w},
        {QStringLiteral("h"), h},
        {QStringLiteral("feather"), feather},
        {QStringLiteral("inverted"), inverted},
    };
}

MaskSettings MaskSettings::fromJson(const QJsonObject &obj) {
    MaskSettings m;
    m.shape = static_cast<MaskShape>(std::clamp(obj.value(QStringLiteral("shape")).toInt(0), 0, 3));
    m.x = obj.value(QStringLiteral("x")).toDouble(0.0);
    m.y = obj.value(QStringLiteral("y")).toDouble(0.0);
    m.w = obj.value(QStringLiteral("w")).toDouble(1.0);
    m.h = obj.value(QStringLiteral("h")).toDouble(1.0);
    m.feather = obj.value(QStringLiteral("feather")).toDouble(0.0);
    m.inverted = obj.value(QStringLiteral("inverted")).toBool(false);
    return m;
}

PropertyTrack &Layer::track(PropId prop) {
    switch (prop) {
    case PropId::PosX:       return posX;
    case PropId::PosY:       return posY;
    case PropId::ScaleX:     return scaleX;
    case PropId::ScaleY:     return scaleY;
    case PropId::Rotation:   return rotation;
    case PropId::Opacity:    return opacity;
    case PropId::Blur:       return blur;
    case PropId::Glow:       return glow;
    case PropId::Contrast:   return contrast;
    case PropId::Saturation: return saturation;
    case PropId::Brightness: return brightness;
    }
    return posX;
}

const PropertyTrack &Layer::track(PropId prop) const {
    return const_cast<Layer *>(this)->track(prop);
}

double Layer::eval(PropId prop, double t) const {
    return track(prop).evaluate(t);
}

bool Layer::isActiveAt(double t) const {
    return visible && t >= startTime - 1e-6 && t <= startTime + duration + 1e-6;
}

double Layer::localTime(double t) const {
    return std::max(0.0, t - startTime);
}

QVector<double> Layer::allKeyframeTimes() const {
    QVector<double> out;
    const PropId props[] = {
        PropId::PosX, PropId::PosY, PropId::ScaleX, PropId::ScaleY,
        PropId::Rotation, PropId::Opacity, PropId::Blur, PropId::Glow,
        PropId::Contrast, PropId::Saturation, PropId::Brightness
    };
    for (PropId p : props) {
        for (const auto &k : track(p).keys) {
            bool exists = false;
            for (double v : out) {
                if (std::abs(v - k.time) < 0.025) {
                    exists = true;
                    break;
                }
            }
            if (!exists) out.push_back(k.time);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

QColor defaultLabelColor(LayerType t) {
    switch (t) {
    case LayerType::Video:  return QColor(QStringLiteral("#3B82F6"));
    case LayerType::Image:  return QColor(QStringLiteral("#06B6D4"));
    case LayerType::Text:   return QColor(QStringLiteral("#22C55E"));
    case LayerType::Shape:  return QColor(QStringLiteral("#F59E0B"));
    case LayerType::Effect: return QColor(QStringLiteral("#8B5CF6"));
    case LayerType::Audio:  return QColor(QStringLiteral("#10B981"));
    }
    return QColor(QStringLiteral("#22C55E"));
}

Layer Layer::createDefault(LayerType type, const QString &name, double compW, double compH) {
    Layer l;
    l.id = makeId();
    l.type = type;
    l.name = name;
    l.labelColor = defaultLabelColor(type);
    l.posX.baseValue = compW * 0.5;
    l.posY.baseValue = compH * 0.5;
    l.scaleX.baseValue = 100.0;
    l.scaleY.baseValue = 100.0;
    l.rotation.baseValue = 0.0;
    l.opacity.baseValue = 100.0;
    l.blur.baseValue = 0.0;
    l.glow.baseValue = 0.0;
    l.contrast.baseValue = 0.0;
    l.saturation.baseValue = 0.0;
    l.brightness.baseValue = 0.0;
    l.duration = 6.0;
    if (type == LayerType::Shape) {
        l.shapeKind = ShapeKind::RoundedRect;
        l.shapeWidth = 480.0;
        l.shapeHeight = 160.0;
        l.cornerRadius = 18.0;
        l.fillColor = QColor(QStringLiteral("#171E2A"));
        l.strokeColor = QColor(QStringLiteral("#22c55e"));
        l.strokeWidth = 3.0;
    } else if (type == LayerType::Effect) {
        l.glow.baseValue = 18.0;
        l.contrast.baseValue = 12.0;
        l.opacity.baseValue = 65.0;
    }
    return l;
}

QJsonObject Layer::toJson() const {
    QJsonArray wf;
    for (float v : audioWaveform) wf.push_back(static_cast<double>(v));
    return QJsonObject{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("type"), static_cast<int>(type)},
        {QStringLiteral("visible"), visible},
        {QStringLiteral("locked"), locked},
        {QStringLiteral("solo"), solo},
        {QStringLiteral("startTime"), startTime},
        {QStringLiteral("duration"), duration},
        {QStringLiteral("mediaOffset"), mediaOffset},
        {QStringLiteral("posX"), posX.toJson()},
        {QStringLiteral("posY"), posY.toJson()},
        {QStringLiteral("scaleX"), scaleX.toJson()},
        {QStringLiteral("scaleY"), scaleY.toJson()},
        {QStringLiteral("rotation"), rotation.toJson()},
        {QStringLiteral("opacity"), opacity.toJson()},
        {QStringLiteral("blur"), blur.toJson()},
        {QStringLiteral("glow"), glow.toJson()},
        {QStringLiteral("contrast"), contrast.toJson()},
        {QStringLiteral("saturation"), saturation.toJson()},
        {QStringLiteral("brightness"), brightness.toJson()},
        {QStringLiteral("anchorX"), anchorX},
        {QStringLiteral("anchorY"), anchorY},
        {QStringLiteral("blendMode"), static_cast<int>(blendMode)},
        {QStringLiteral("labelColor"), colorToStr(labelColor)},
        {QStringLiteral("mediaPath"), mediaPath},
        {QStringLiteral("removeBackground"), removeBackground},
        {QStringLiteral("bgRemovalTolerance"), bgRemovalTolerance},
        {QStringLiteral("volume"), volume},
        {QStringLiteral("audioWaveform"), wf},
        {QStringLiteral("text"), text},
        {QStringLiteral("fontFamily"), fontFamily},
        {QStringLiteral("fontSize"), fontSize},
        {QStringLiteral("fontBold"), fontBold},
        {QStringLiteral("letterSpacing"), letterSpacing},
        {QStringLiteral("textColor"), colorToStr(textColor)},
        {QStringLiteral("glowColor"), colorToStr(glowColor)},
        {QStringLiteral("textPreset"), static_cast<int>(textPreset)},
        {QStringLiteral("shapeKind"), static_cast<int>(shapeKind)},
        {QStringLiteral("shapeWidth"), shapeWidth},
        {QStringLiteral("shapeHeight"), shapeHeight},
        {QStringLiteral("cornerRadius"), cornerRadius},
        {QStringLiteral("fillColor"), colorToStr(fillColor)},
        {QStringLiteral("strokeColor"), colorToStr(strokeColor)},
        {QStringLiteral("strokeWidth"), strokeWidth},
        {QStringLiteral("hasFill"), hasFill},
        {QStringLiteral("chromaKey"), chromaKey.toJson()},
        {QStringLiteral("dropShadow"), dropShadow.toJson()},
        {QStringLiteral("mask"), mask.toJson()},
    };
}

Layer Layer::fromJson(const QJsonObject &obj) {
    Layer l;
    l.id = obj.value(QStringLiteral("id")).toString(makeId());
    l.name = obj.value(QStringLiteral("name")).toString(QStringLiteral("Strat"));
    l.type = static_cast<LayerType>(std::clamp(obj.value(QStringLiteral("type")).toInt(2), 0, 5));
    l.visible = obj.value(QStringLiteral("visible")).toBool(true);
    l.locked = obj.value(QStringLiteral("locked")).toBool(false);
    l.solo = obj.value(QStringLiteral("solo")).toBool(false);
    l.startTime = obj.value(QStringLiteral("startTime")).toDouble(0.0);
    l.duration = std::max(0.05, obj.value(QStringLiteral("duration")).toDouble(5.0));
    l.mediaOffset = obj.value(QStringLiteral("mediaOffset")).toDouble(0.0);
    l.posX = PropertyTrack::fromJson(obj.value(QStringLiteral("posX")).toObject(), 960.0);
    l.posY = PropertyTrack::fromJson(obj.value(QStringLiteral("posY")).toObject(), 540.0);
    l.scaleX = PropertyTrack::fromJson(obj.value(QStringLiteral("scaleX")).toObject(), 100.0);
    l.scaleY = PropertyTrack::fromJson(obj.value(QStringLiteral("scaleY")).toObject(), 100.0);
    l.rotation = PropertyTrack::fromJson(obj.value(QStringLiteral("rotation")).toObject(), 0.0);
    l.opacity = PropertyTrack::fromJson(obj.value(QStringLiteral("opacity")).toObject(), 100.0);
    l.blur = PropertyTrack::fromJson(obj.value(QStringLiteral("blur")).toObject(), 0.0);
    l.glow = PropertyTrack::fromJson(obj.value(QStringLiteral("glow")).toObject(), 0.0);
    l.contrast = PropertyTrack::fromJson(obj.value(QStringLiteral("contrast")).toObject(), 0.0);
    l.saturation = PropertyTrack::fromJson(obj.value(QStringLiteral("saturation")).toObject(), 0.0);
    l.brightness = PropertyTrack::fromJson(obj.value(QStringLiteral("brightness")).toObject(), 0.0);
    l.anchorX = obj.value(QStringLiteral("anchorX")).toDouble(0.5);
    l.anchorY = obj.value(QStringLiteral("anchorY")).toDouble(0.5);
    l.blendMode = static_cast<BlendMode>(std::clamp(obj.value(QStringLiteral("blendMode")).toInt(0), 0, 4));
    l.labelColor = colorFromStr(obj.value(QStringLiteral("labelColor")).toString(), defaultLabelColor(l.type));
    l.mediaPath = obj.value(QStringLiteral("mediaPath")).toString();
    l.removeBackground = obj.value(QStringLiteral("removeBackground")).toBool(false);
    l.bgRemovalTolerance = obj.value(QStringLiteral("bgRemovalTolerance")).toDouble(0.22);
    l.volume = obj.value(QStringLiteral("volume")).toDouble(1.0);
    for (const auto &v : obj.value(QStringLiteral("audioWaveform")).toArray()) {
        l.audioWaveform.push_back(static_cast<float>(v.toDouble(0.0)));
    }
    l.text = obj.value(QStringLiteral("text")).toString(QStringLiteral("OMA MOTION"));
    l.fontFamily = obj.value(QStringLiteral("fontFamily")).toString(QStringLiteral("Inter"));
    l.fontSize = std::max(8, obj.value(QStringLiteral("fontSize")).toInt(76));
    l.fontBold = obj.value(QStringLiteral("fontBold")).toBool(true);
    l.letterSpacing = obj.value(QStringLiteral("letterSpacing")).toDouble(4.0);
    l.textColor = colorFromStr(obj.value(QStringLiteral("textColor")).toString(), l.textColor);
    l.glowColor = colorFromStr(obj.value(QStringLiteral("glowColor")).toString(), l.glowColor);
    l.textPreset = static_cast<TextPreset>(std::clamp(obj.value(QStringLiteral("textPreset")).toInt(0), 0, 6));
    l.shapeKind = static_cast<ShapeKind>(std::clamp(obj.value(QStringLiteral("shapeKind")).toInt(1), 0, 5));
    l.shapeWidth = std::max(4.0, obj.value(QStringLiteral("shapeWidth")).toDouble(420.0));
    l.shapeHeight = std::max(4.0, obj.value(QStringLiteral("shapeHeight")).toDouble(180.0));
    l.cornerRadius = obj.value(QStringLiteral("cornerRadius")).toDouble(20.0);
    l.fillColor = colorFromStr(obj.value(QStringLiteral("fillColor")).toString(), l.fillColor);
    l.strokeColor = colorFromStr(obj.value(QStringLiteral("strokeColor")).toString(), l.strokeColor);
    l.strokeWidth = obj.value(QStringLiteral("strokeWidth")).toDouble(3.0);
    l.hasFill = obj.value(QStringLiteral("hasFill")).toBool(true);
    l.chromaKey = ChromaKeyEffect::fromJson(obj.value(QStringLiteral("chromaKey")).toObject());
    l.dropShadow = DropShadowEffect::fromJson(obj.value(QStringLiteral("dropShadow")).toObject());
    l.mask = MaskSettings::fromJson(obj.value(QStringLiteral("mask")).toObject());
    return l;
}

Layer *MotionProject::findLayer(const QString &id) {
    for (auto &l : layers) {
        if (l.id == id) return &l;
    }
    return nullptr;
}

const Layer *MotionProject::findLayer(const QString &id) const {
    for (const auto &l : layers) {
        if (l.id == id) return &l;
    }
    return nullptr;
}

QJsonObject MotionProject::toJson() const {
    QJsonArray larr;
    for (const auto &l : layers) larr.push_back(l.toJson());
    QJsonArray barr;
    for (const auto &b : beatMarkers) barr.push_back(b.toJson());
    return QJsonObject{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("name"), name},
        {QStringLiteral("width"), width},
        {QStringLiteral("height"), height},
        {QStringLiteral("fps"), fps},
        {QStringLiteral("duration"), duration},
        {QStringLiteral("backgroundColor"), colorToStr(backgroundColor)},
        {QStringLiteral("bpm"), bpm},
        {QStringLiteral("layers"), larr},
        {QStringLiteral("beatMarkers"), barr},
    };
}

MotionProject MotionProject::fromJson(const QJsonObject &obj) {
    MotionProject p;
    p.name = obj.value(QStringLiteral("name")).toString(QStringLiteral("Proiect OmaMotion"));
    p.width = std::clamp(obj.value(QStringLiteral("width")).toInt(1920), 64, 7680);
    p.height = std::clamp(obj.value(QStringLiteral("height")).toInt(1080), 64, 4320);
    p.fps = std::clamp(obj.value(QStringLiteral("fps")).toInt(60), 1, 120);
    p.duration = std::max(0.5, obj.value(QStringLiteral("duration")).toDouble(10.0));
    p.backgroundColor = colorFromStr(obj.value(QStringLiteral("backgroundColor")).toString(), p.backgroundColor);
    p.bpm = obj.value(QStringLiteral("bpm")).toDouble(0.0);
    for (const auto &v : obj.value(QStringLiteral("layers")).toArray()) {
        if (v.isObject()) p.layers.push_back(Layer::fromJson(v.toObject()));
    }
    for (const auto &v : obj.value(QStringLiteral("beatMarkers")).toArray()) {
        if (v.isObject()) p.beatMarkers.push_back(BeatMarker::fromJson(v.toObject()));
    }
    return p;
}

bool MotionProject::saveToFile(const QString &path, QString *errOut) const {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errOut) *errOut = f.errorString();
        return false;
    }
    const QJsonDocument doc(toJson());
    f.write(doc.toJson(QJsonDocument::Indented));
    return true;
}

bool MotionProject::loadFromFile(const QString &path, QString *errOut) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errOut) *errOut = f.errorString();
        return false;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errOut) *errOut = err.errorString();
        return false;
    }
    *this = MotionProject::fromJson(doc.object());
    return true;
}

MotionProject MotionProject::createBlank(int w, int h, int fps, double duration) {
    MotionProject p;
    p.name = tr("Compoziție Nouă", "New Composition");
    p.width = w;
    p.height = h;
    p.fps = fps;
    p.duration = duration;
    p.backgroundColor = QColor(QStringLiteral("#0B0E13"));
    return p;
}

MotionProject MotionProject::createDemoTrailer() {
    MotionProject p = createBlank(1920, 1080, 60, 10.0);
    p.name = QStringLiteral("OmaMotion • Trailer Studio");
    p.bpm = 120.0;

    // Beat markers every 0.5s (120 BPM)
    for (double t = 0.0; t <= 10.0; t += 0.5) {
        p.beatMarkers.push_back(BeatMarker{t, (std::fmod(t, 2.0) < 0.05) ? 1.0 : 0.55});
    }

    // 1. Top Title: CODE. AUTOMATE. UNLIMITED.
    Layer title = Layer::createDefault(LayerType::Text, tr("Titlu Principal", "Main Title"), 1920, 1080);
    title.text = QStringLiteral("CODE. AUTOMATE. UNLIMITED.");
    title.fontSize = 64;
    title.letterSpacing = 5.0;
    title.textColor = QColor(QStringLiteral("#E7EDF7"));
    title.glowColor = QColor(QStringLiteral("#22c55e"));
    title.textPreset = TextPreset::NeonGlow;
    title.startTime = 0.4;
    title.duration = 9.4;
    title.posY.baseValue = 500.0;
    title.glow.baseValue = 28.0;
    title.opacity.setKeyframe(0.4, 0.0, EasingType::EaseOut);
    title.opacity.setKeyframe(1.2, 100.0, EasingType::EasyEase);
    title.opacity.setKeyframe(9.1, 100.0, EasingType::EaseIn);
    title.opacity.setKeyframe(9.8, 0.0, EasingType::EaseIn);
    title.scaleX.setKeyframe(0.4, 82.0, EasingType::EaseOut);
    title.scaleX.setKeyframe(1.3, 100.0, EasingType::EasyEase);
    title.scaleY.setKeyframe(0.4, 82.0, EasingType::EaseOut);
    title.scaleY.setKeyframe(1.3, 100.0, EasingType::EasyEase);
    title.dropShadow.enabled = true;
    title.dropShadow.blur = 26.0;
    title.dropShadow.offsetY = 8.0;

    // 2. Subtitle
    Layer sub = Layer::createDefault(LayerType::Text, tr("Subtitlu Cinema", "Cinema Subtitle"), 1920, 1080);
    sub.text = QStringLiteral("OMAMOTION • STUDIO NATIV C++20 + FANTASI AI");
    sub.fontSize = 30;
    sub.fontBold = true;
    sub.letterSpacing = 7.0;
    sub.textColor = QColor(QStringLiteral("#22c55e"));
    sub.textPreset = TextPreset::Typewriter;
    sub.startTime = 1.6;
    sub.duration = 8.0;
    sub.posY.baseValue = 605.0;
    sub.opacity.setKeyframe(1.6, 0.0, EasingType::EaseOut);
    sub.opacity.setKeyframe(2.1, 100.0, EasingType::EasyEase);
    sub.opacity.setKeyframe(9.0, 100.0, EasingType::EaseIn);
    sub.opacity.setKeyframe(9.6, 0.0, EasingType::EaseIn);

    // 3. Accent Ring (center energy ring)
    Layer ring = Layer::createDefault(LayerType::Shape, tr("Inel Energie", "Energy Ring"), 1920, 1080);
    ring.shapeKind = ShapeKind::Ring;
    ring.shapeWidth = 540.0;
    ring.shapeHeight = 540.0;
    ring.hasFill = false;
    ring.strokeColor = QColor(QStringLiteral("#8B5CF6"));
    ring.strokeWidth = 4.0;
    ring.blendMode = BlendMode::Add;
    ring.glow.baseValue = 22.0;
    ring.startTime = 0.0;
    ring.duration = 10.0;
    ring.opacity.setKeyframe(0.0, 0.0, EasingType::EaseOut);
    ring.opacity.setKeyframe(1.2, 55.0, EasingType::EasyEase);
    ring.opacity.setKeyframe(9.2, 55.0, EasingType::EaseIn);
    ring.opacity.setKeyframe(10.0, 0.0, EasingType::EaseIn);
    ring.scaleX.setKeyframe(0.0, 45.0, EasingType::EaseOut);
    ring.scaleX.setKeyframe(2.5, 105.0, EasingType::EasyEase);
    ring.scaleX.setKeyframe(5.0, 118.0, EasingType::EasyEase);
    ring.scaleX.setKeyframe(7.5, 104.0, EasingType::EasyEase);
    ring.scaleX.setKeyframe(10.0, 128.0, EasingType::EaseOut);
    ring.scaleY = ring.scaleX;
    ring.rotation.setKeyframe(0.0, 0.0, EasingType::Linear);
    ring.rotation.setKeyframe(10.0, 180.0, EasingType::Linear);

    // 4. Lower Hairline Bar
    Layer bar = Layer::createDefault(LayerType::Shape, tr("Bară Accent Studio", "Studio Accent Bar"), 1920, 1080);
    bar.shapeKind = ShapeKind::RoundedRect;
    bar.shapeWidth = 760.0;
    bar.shapeHeight = 4.0;
    bar.cornerRadius = 2.0;
    bar.fillColor = QColor(QStringLiteral("#22c55e"));
    bar.strokeWidth = 0.0;
    bar.glow.baseValue = 16.0;
    bar.posY.baseValue = 556.0;
    bar.startTime = 0.8;
    bar.duration = 8.9;
    bar.scaleX.setKeyframe(0.8, 0.0, EasingType::EaseOut);
    bar.scaleX.setKeyframe(1.8, 100.0, EasingType::EasyEase);
    bar.opacity.setKeyframe(9.0, 100.0, EasingType::EaseIn);
    bar.opacity.setKeyframe(9.7, 0.0, EasingType::EaseIn);

    // 5. Ambient Glow Card
    Layer bgGlow = Layer::createDefault(LayerType::Shape, tr("Aură Fundal Neon", "Neon Backdrop Glow"), 1920, 1080);
    bgGlow.shapeKind = ShapeKind::Ellipse;
    bgGlow.shapeWidth = 1100.0;
    bgGlow.shapeHeight = 480.0;
    bgGlow.fillColor = QColor(34, 197, 94, 38);
    bgGlow.strokeWidth = 0.0;
    bgGlow.blur.baseValue = 42.0;
    bgGlow.blendMode = BlendMode::Screen;
    bgGlow.startTime = 0.0;
    bgGlow.duration = 10.0;
    bgGlow.opacity.setKeyframe(0.0, 30.0, EasingType::EasyEase);
    bgGlow.opacity.setKeyframe(2.5, 85.0, EasingType::EasyEase);
    bgGlow.opacity.setKeyframe(5.0, 50.0, EasingType::EasyEase);
    bgGlow.opacity.setKeyframe(7.5, 90.0, EasingType::EasyEase);
    bgGlow.opacity.setKeyframe(10.0, 25.0, EasingType::EasyEase);

    p.layers.push_back(title);
    p.layers.push_back(sub);
    p.layers.push_back(bar);
    p.layers.push_back(ring);
    p.layers.push_back(bgGlow);
    return p;
}

QString layerTypeLabel(LayerType t) {
    switch (t) {
    case LayerType::Video:  return tr("Video", "Video");
    case LayerType::Image:  return tr("Imagine", "Image");
    case LayerType::Text:   return tr("Text", "Text");
    case LayerType::Shape:  return tr("Formă", "Shape");
    case LayerType::Effect: return tr("Efect", "Effect");
    case LayerType::Audio:  return tr("Audio", "Audio");
    }
    return tr("Strat", "Layer");
}

QString blendModeLabel(BlendMode m) {
    switch (m) {
    case BlendMode::Normal:   return QStringLiteral("Normal");
    case BlendMode::Add:      return tr("Adăugare (Add)", "Add");
    case BlendMode::Screen:   return QStringLiteral("Screen");
    case BlendMode::Multiply: return QStringLiteral("Multiply");
    case BlendMode::Overlay:  return QStringLiteral("Overlay");
    }
    return QStringLiteral("Normal");
}

QString easingLabel(EasingType e) {
    switch (e) {
    case EasingType::Linear:      return tr("Liniar", "Linear");
    case EasingType::EaseIn:      return QStringLiteral("Ease In");
    case EasingType::EaseOut:     return QStringLiteral("Ease Out");
    case EasingType::EasyEase:    return QStringLiteral("Easy Ease");
    case EasingType::CubicBezier: return QStringLiteral("Cubic Bezier");
    }
    return QStringLiteral("Easy Ease");
}

QString textPresetLabel(TextPreset p) {
    switch (p) {
    case TextPreset::None:       return tr("Fără preset", "No preset");
    case TextPreset::BeatPop:    return tr("Apariție pe ritm", "Beat Pop");
    case TextPreset::Glitch:     return QStringLiteral("Glitch");
    case TextPreset::NeonGlow:   return QStringLiteral("Neon Glow");
    case TextPreset::Typewriter: return tr("Mașină de scris", "Typewriter");
    case TextPreset::SlideZoom:  return tr("Slide & Zoom", "Slide & Zoom");
    case TextPreset::BlurReveal: return tr("Blur Reveal", "Blur Reveal");
    }
    return tr("Fără preset", "No preset");
}

QString propLabel(PropId p) {
    switch (p) {
    case PropId::PosX:       return tr("Poziție X", "Position X");
    case PropId::PosY:       return tr("Poziție Y", "Position Y");
    case PropId::ScaleX:     return tr("Scară X %", "Scale X %");
    case PropId::ScaleY:     return tr("Scară Y %", "Scale Y %");
    case PropId::Rotation:   return tr("Rotație °", "Rotation °");
    case PropId::Opacity:    return tr("Opacitate %", "Opacity %");
    case PropId::Blur:       return tr("Blur (Estompare)", "Gaussian Blur");
    case PropId::Glow:       return tr("Strălucire (Glow)", "Glow");
    case PropId::Contrast:   return QStringLiteral("Contrast");
    case PropId::Saturation: return tr("Saturație", "Saturation");
    case PropId::Brightness: return tr("Luminozitate", "Brightness");
    }
    return QString();
}

} // namespace omamotion
