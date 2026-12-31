#include <QtTest/QtTest>

#include "audio_sync.hpp"
#include "bg_remover.hpp"
#include "compositor.hpp"
#include "effects_pipeline.hpp"
#include "fantasi_ai.hpp"
#include "i18n.hpp"
#include "mainwindow.hpp"
#include "model.hpp"
#include "undo_commands.hpp"
#include "video_exporter.hpp"

#include <QFileInfo>
#include <QTemporaryDir>
#include <QUndoStack>
#include <cmath>

using namespace omamotion;

class OmaMotionTests : public QObject {
    Q_OBJECT

private slots:
    void testEasingAndKeyframes() {
        QCOMPARE(evaluateEasing(0.0, EasingType::Linear), 0.0);
        QCOMPARE(evaluateEasing(1.0, EasingType::Linear), 1.0);
        QVERIFY(evaluateEasing(0.25, EasingType::EaseIn) < 0.25);
        QVERIFY(evaluateEasing(0.25, EasingType::EaseOut) > 0.25);
        QVERIFY(std::abs(evaluateEasing(0.5, EasingType::EasyEase) - 0.5) < 0.02);
        QVERIFY(evaluateEasing(0.5, EasingType::CubicBezier, 0.2, 0.9, 0.2, 1.0) > 0.7);

        PropertyTrack trk;
        trk.baseValue = 10.0;
        trk.setKeyframe(0.0, 0.0, EasingType::Linear);
        trk.setKeyframe(2.0, 100.0, EasingType::Linear);
        QVERIFY(std::abs(trk.evaluate(1.0) - 50.0) < 0.01);
        QVERIFY(trk.removeKeyframeAt(0.0));
        QVERIFY(std::abs(trk.evaluate(0.0) - 100.0) < 0.01);
    }

    void testProjectJsonRoundTripWithNewEffects() {
        MotionProject p = MotionProject::createDemoTrailer();
        QVERIFY(!p.layers.isEmpty());

        // Ensure new Pro effects are enabled in the demo trailer FX layer
        const Layer &fxLayer = p.layers.first();
        QVERIFY(fxLayer.chromaticAberration.enabled);
        QVERIFY(fxLayer.filmGrain.enabled);
        QVERIFY(fxLayer.vignette.enabled);
        QVERIFY(fxLayer.halationGlow.enabled);

        // Configure the remaining two new effects to verify round-trip
        p.layers[0].motionBlur.enabled = true;
        p.layers[0].motionBlur.angle = 32.5;
        p.layers[0].motionBlur.distance = 16.0;
        p.layers[0].duotoneGrade.enabled = true;
        p.layers[0].duotoneGrade.mix = 42.0;

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.path() + QStringLiteral("/demo-pro.omamotion");
        QString err;
        QVERIFY2(p.saveToFile(path, &err), qPrintable(err));

        MotionProject loaded;
        QVERIFY2(loaded.loadFromFile(path, &err), qPrintable(err));
        QCOMPARE(loaded.width, 1920);
        QCOMPARE(loaded.height, 1080);
        QCOMPARE(loaded.fps, 60);
        QCOMPARE(loaded.layers.size(), p.layers.size());
        QVERIFY(loaded.layers[0].chromaticAberration.enabled);
        QVERIFY(std::abs(loaded.layers[0].chromaticAberration.offsetX - 3.5) < 0.01);
        QVERIFY(loaded.layers[0].filmGrain.enabled);
        QVERIFY(loaded.layers[0].vignette.enabled);
        QVERIFY(loaded.layers[0].halationGlow.enabled);
        QVERIFY(loaded.layers[0].motionBlur.enabled);
        QVERIFY(std::abs(loaded.layers[0].motionBlur.angle - 32.5) < 0.01);
        QVERIFY(loaded.layers[0].duotoneGrade.enabled);
        QVERIFY(std::abs(loaded.layers[0].duotoneGrade.mix - 42.0) < 0.01);
    }

    void testExpandedUndoRedoStack() {
        MotionProject p = MotionProject::createDemoTrailer();
        QString sel = p.layers.first().id;
        int structEvents = 0;
        int visualEvents = 0;

        UndoContext ctx;
        ctx.project = &p;
        ctx.selectedLayerId = &sel;
        ctx.onStructureChanged = [&]() { ++structEvents; };
        ctx.onVisualChanged = [&]() { ++visualEvents; };

        QUndoStack stack;
        const int origCount = p.layers.size();

        // 1. Add Layer
        Layer added = Layer::createDefault(LayerType::Shape, QStringLiteral("Test Shape"), 1920, 1080);
        stack.push(new AddLayerCommand(ctx, added, 0));
        QCOMPARE(p.layers.size(), origCount + 1);
        QCOMPARE(sel, added.id);
        stack.undo();
        QCOMPARE(p.layers.size(), origCount);
        stack.redo();
        QCOMPARE(p.layers.size(), origCount + 1);

        // 2. Rename Layer
        stack.push(new RenameLayerCommand(ctx, added.id, QStringLiteral("Test Shape"), QStringLiteral("Renamed")));
        QCOMPARE(p.findLayer(added.id)->name, QStringLiteral("Renamed"));
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->name, QStringLiteral("Test Shape"));
        stack.redo();
        QCOMPARE(p.findLayer(added.id)->name, QStringLiteral("Renamed"));

        // 3. Toggle Visible / Lock / Solo
        stack.push(new ToggleLayerFlagCommand(ctx, added.id, LayerFlag::Visible, true, false));
        QCOMPARE(p.findLayer(added.id)->visible, false);
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->visible, true);

        stack.push(new ToggleLayerFlagCommand(ctx, added.id, LayerFlag::Locked, false, true));
        QCOMPARE(p.findLayer(added.id)->locked, true);
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->locked, false);

        stack.push(new ToggleLayerFlagCommand(ctx, added.id, LayerFlag::Solo, false, true));
        QCOMPARE(p.findLayer(added.id)->solo, true);
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->solo, false);

        // 4. Blend Mode
        stack.push(new ChangeBlendModeCommand(ctx, added.id, BlendMode::Normal, BlendMode::Screen));
        QCOMPARE(p.findLayer(added.id)->blendMode, BlendMode::Screen);
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->blendMode, BlendMode::Normal);

        // 5. Reorder Layer
        const QString firstId = p.layers[0].id;
        const QString secondId = p.layers[1].id;
        stack.push(new ReorderLayerCommand(ctx, 0, 1));
        QCOMPARE(p.layers[0].id, secondId);
        QCOMPARE(p.layers[1].id, firstId);
        stack.undo();
        QCOMPARE(p.layers[0].id, firstId);

        // 6. Duplicate Layer
        const int beforeDup = p.layers.size();
        stack.push(new DuplicateLayerCommand(ctx, added.id, QStringLiteral("dup-id-1234")));
        QCOMPARE(p.layers.size(), beforeDup + 1);
        QVERIFY(p.findLayer(QStringLiteral("dup-id-1234")) != nullptr);
        stack.undo();
        QCOMPARE(p.layers.size(), beforeDup);

        // 7. Property Edit (PosX)
        PropertyTrack pxBefore = p.findLayer(added.id)->posX;
        PropertyTrack pxAfter = pxBefore;
        pxAfter.baseValue = 1234.0;
        stack.push(new LayerTrackCommand(ctx, added.id, PropId::PosX, pxBefore, pxAfter));
        QCOMPARE(p.findLayer(added.id)->posX.baseValue, 1234.0);
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->posX.baseValue, pxBefore.baseValue);

        // 8. Keyframe Toggle & Move & Easing Change
        stack.push(makeToggleKeyframeCommand(ctx, added.id, PropId::Opacity, 1.5, EasingType::Linear));
        QCOMPARE(p.findLayer(added.id)->opacity.keys.size(), 1);
        stack.push(makeMoveKeyframeCommand(ctx, added.id, PropId::Opacity, 0, 3.0, 45.0));
        QVERIFY(std::abs(p.findLayer(added.id)->opacity.keys[0].time - 3.0) < 0.01);
        stack.push(makeChangeEasingCommand(ctx, added.id, 3.0, EasingType::CubicBezier, 0.1, 0.8, 0.2, 1.0));
        QCOMPARE(p.findLayer(added.id)->opacity.keys[0].easing, EasingType::CubicBezier);
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->opacity.keys[0].easing, EasingType::Linear);
        stack.undo();
        QVERIFY(std::abs(p.findLayer(added.id)->opacity.keys[0].time - 1.5) < 0.01);
        stack.undo();
        QCOMPARE(p.findLayer(added.id)->opacity.keys.size(), 0);

        // 9. Clip Trim / Move
        const double os = p.findLayer(added.id)->startTime;
        const double od = p.findLayer(added.id)->duration;
        stack.push(new SetLayerTimingCommand(ctx, added.id, os, od, 2.0, 4.5));
        QVERIFY(std::abs(p.findLayer(added.id)->startTime - 2.0) < 0.01);
        QVERIFY(std::abs(p.findLayer(added.id)->duration - 4.5) < 0.01);
        stack.undo();
        QVERIFY(std::abs(p.findLayer(added.id)->startTime - os) < 0.01);

        // 10. Effects Modify
        LayerEffects fxBefore = p.findLayer(added.id)->effectsSnapshot();
        LayerEffects fxAfter = fxBefore;
        fxAfter.chromaticAberration.enabled = true;
        fxAfter.chromaticAberration.offsetX = 7.0;
        fxAfter.filmGrain.enabled = true;
        stack.push(new ModifyEffectCommand(ctx, added.id, fxBefore, fxAfter));
        QVERIFY(p.findLayer(added.id)->chromaticAberration.enabled);
        QVERIFY(p.findLayer(added.id)->filmGrain.enabled);
        stack.undo();
        QVERIFY(!p.findLayer(added.id)->chromaticAberration.enabled);

        // 11. Composition Settings
        CompSettings csBefore = p.compSettings();
        CompSettings csAfter = csBefore;
        csAfter.width = 3840;
        csAfter.height = 2160;
        csAfter.fps = 30;
        stack.push(new CompSettingsCommand(ctx, csBefore, csAfter));
        QCOMPARE(p.width, 3840);
        QCOMPARE(p.fps, 30);
        stack.undo();
        QCOMPARE(p.width, 1920);
        QCOMPARE(p.fps, 60);

        // 12. Remove Layer
        const int beforeRem = p.layers.size();
        stack.push(new RemoveLayerCommand(ctx, added.id));
        QCOMPARE(p.layers.size(), beforeRem - 1);
        stack.undo();
        QCOMPARE(p.layers.size(), beforeRem);

        QVERIFY(structEvents > 0);
        QVERIFY(visualEvents > 0);
    }

    void testSixNewVisualEffectsPipeline() {
        // Synthetic high-contrast test card
        QImage base(120, 80, QImage::Format_ARGB32_Premultiplied);
        base.fill(QColor(20, 24, 34));
        QPainter p(&base);
        p.fillRect(36, 20, 48, 40, QColor(240, 245, 255));
        p.fillRect(46, 30, 28, 20, QColor(34, 197, 94));
        p.end();

        // 1. Chromatic Aberration shifts red vs blue horizontally
        const QImage ca = fx::applyChromaticAberration(base, 6.0, 0.0);
        QVERIFY(ca != base);
        QVERIFY(qRed(ca.pixel(88, 40)) > qBlue(ca.pixel(88, 40))); // Red shifted right

        // 2. Film Grain produces deterministic per-seed analog texture
        const QImage g1 = fx::applyFilmGrain(base, 40.0, 1.0, 100);
        const QImage g1b = fx::applyFilmGrain(base, 40.0, 1.0, 100);
        const QImage g2 = fx::applyFilmGrain(base, 40.0, 1.0, 101);
        QCOMPARE(g1, g1b);
        QVERIFY(g1 != g2);
        QVERIFY(g1 != base);

        // 3. Vignette darkens corners relative to center
        const QImage vig = fx::applyVignette(base, 80.0, 50.0, QColor(0, 0, 0));
        QVERIFY(qRed(vig.pixel(2, 2)) < qRed(base.pixel(2, 2)));
        QVERIFY(qAbs(qRed(vig.pixel(60, 40)) - qRed(base.pixel(60, 40))) <= 1);

        // 4. Directional Motion Blur smears horizontally
        const QImage mb = fx::applyDirectionalMotionBlur(base, 0.0, 18.0);
        QVERIFY(mb != base);
        QVERIFY(qRed(mb.pixel(30, 40)) > qRed(base.pixel(30, 40))); // Smeared left edge

        // 5. Radial / Halation Glow blooms around bright center
        const QImage hal = fx::applyHalationGlow(base, 0.55, 14.0, 120.0, QColor(255, 120, 60));
        QVERIFY(hal != base);
        QVERIFY(qRed(hal.pixel(32, 40)) > qRed(base.pixel(32, 40)));

        // 6. Duotone / LUT Color Grade tints shadows & highlights
        const QImage duo = fx::applyDuotoneGrade(base, QColor(10, 20, 80), QColor(255, 200, 40), 100.0);
        QVERIFY(duo != base);
        QVERIFY(qBlue(duo.pixel(4, 4)) > qRed(duo.pixel(4, 4)));
        QVERIFY(qRed(duo.pixel(38, 22)) > qBlue(duo.pixel(38, 22)));
    }

    void testCompositorRendersFramesAndEffects() {
        MotionProject p = MotionProject::createDemoTrailer();
        Compositor comp;
        const QImage f1 = comp.renderFrame(p, 0.5, 640, 360, false);
        const QImage f2 = comp.renderFrame(p, 2.5, 640, 360, false);
        QCOMPARE(f1.size(), QSize(640, 360));
        QCOMPARE(f2.size(), QSize(640, 360));
        QVERIFY(f1 != f2);

        bool hasNonBg = false;
        const QRgb bg = p.backgroundColor.rgb();
        for (int y = 100; y < 260 && !hasNonBg; ++y) {
            for (int x = 100; x < 540; ++x) {
                if (f2.pixel(x, y) != bg) { hasNonBg = true; break; }
            }
        }
        QVERIFY2(hasNonBg, "Rendered demo frame should contain visible animated graphics!");

        // Disable adjustment layer for pure alpha transparency verification
        p.layers[0].visible = false;
        const QImage fAlpha = comp.renderFrame(p, 2.5, 320, 180, true);
        QVERIFY(qAlpha(fAlpha.pixel(2, 2)) == 0);
    }

    void testBgRemoverAndChromaKey() {
        QImage img(100, 100, QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(0, 220, 0));
        for (int y = 30; y < 70; ++y) {
            for (int x = 30; x < 70; ++x) {
                img.setPixelColor(x, y, QColor(240, 60, 40));
            }
        }
        const QImage ck = fx::applyChromaKey(img, QColor(0, 220, 0), 0.30, 0.08);
        QVERIFY(qAlpha(ck.pixel(5, 5)) < 20);
        QVERIFY(qAlpha(ck.pixel(50, 50)) > 230);

        const QImage autoCut = removeBackgroundAuto(img, 0.25, 0.08);
        QVERIFY(qAlpha(autoCut.pixel(2, 2)) < 30);
        QVERIFY(qAlpha(autoCut.pixel(50, 50)) > 200);
    }

    void testFantasiLocalPromptParserAndBuilder() {
        const FantasiMotionPlan plan = FantasiAi::parsePromptToMotionPlan(
            QStringLiteral("Fantasi, fă un intro de 12 secunde cu logo-ul meu și textul \"RYOKU STUDIO PRO\" pe ritm electronic glitch neon"));
        QVERIFY(std::abs(plan.durationSec - 12.0) < 0.1);
        QVERIFY(plan.title.contains(QStringLiteral("RYOKU STUDIO PRO")));
        QVERIFY(plan.includeLogoSlot);

        const MotionProject built = FantasiAi::buildProjectFromPlan(plan, 1280, 720, 30);
        QVERIFY(std::abs(built.duration - 12.0) < 0.1);
        QVERIFY(!built.layers.isEmpty());
    }

    void testFfmpegExportMp4AndWebmAlpha() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MotionProject p = MotionProject::createDemoTrailer();
        p.layers[0].visible = false;
        p.duration = 0.4;
        Compositor comp;
        VideoExporter exporter;

        ExportSettings mp4;
        mp4.outputPath = dir.path() + QStringLiteral("/test.mp4");
        mp4.format = ExportFormat::Mp4H264;
        mp4.width = 640;
        mp4.height = 360;
        mp4.fps = 24;
        mp4.durationSec = 0.4;
        mp4.useVaapi = false;
        QString err;
        QVERIFY2(exporter.exportSync(mp4, [&](double t) { return comp.renderFrame(p, t, 640, 360, false); }, nullptr, &err), qPrintable(err));
        QVERIFY(QFileInfo(mp4.outputPath).size() > 1000);

        ExportSettings webm = mp4;
        webm.outputPath = dir.path() + QStringLiteral("/test.webm");
        webm.format = ExportFormat::WebmAlpha;
        QVERIFY2(exporter.exportSync(webm, [&](double t) { return comp.renderFrame(p, t, 640, 360, true); }, nullptr, &err), qPrintable(err));
        QVERIFY(QFileInfo(webm.outputPath).size() > 1000);
    }

    void testMainWindowStartupLangToggleAndUndo() {
        setLanguage(Lang::Ro);
        MainWindow w;
        w.resize(1440, 900);
        w.setPlayTime(2.5);
        w.show();
        QTest::qWait(100);
        QVERIFY(w.previewWidget() != nullptr);
        QVERIFY(w.timelineWidget() != nullptr);
        QVERIFY(w.layerListWidget() != nullptr);
        QVERIFY(w.undoStack() != nullptr);

        const int initialLayers = w.project().layers.size();
        w.addLayerWithUndo(LayerType::Text);
        QCOMPARE(w.project().layers.size(), initialLayers + 1);
        w.undoStack()->undo();
        QCOMPARE(w.project().layers.size(), initialLayers);
        w.undoStack()->redo();
        QCOMPARE(w.project().layers.size(), initialLayers + 1);

        w.toggleLanguage();
        QVERIFY(!isRo());
        w.toggleLanguage();
        QVERIFY(isRo());
    }
};

QTEST_MAIN(OmaMotionTests)
#include "omamotion_tests.moc"
