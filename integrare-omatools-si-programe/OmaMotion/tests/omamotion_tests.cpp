#include <QtTest/QtTest>

#include "audio_sync.hpp"
#include "bg_remover.hpp"
#include "compositor.hpp"
#include "fantasi_ai.hpp"
#include "i18n.hpp"
#include "mainwindow.hpp"
#include "model.hpp"
#include "video_exporter.hpp"

#include <QFileInfo>
#include <QTemporaryDir>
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

    void testProjectJsonRoundTrip() {
        MotionProject p = MotionProject::createDemoTrailer();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.path() + QStringLiteral("/demo.omamotion");
        QString err;
        QVERIFY2(p.saveToFile(path, &err), qPrintable(err));

        MotionProject loaded;
        QVERIFY2(loaded.loadFromFile(path, &err), qPrintable(err));
        QCOMPARE(loaded.width, 1920);
        QCOMPARE(loaded.height, 1080);
        QCOMPARE(loaded.fps, 60);
        QCOMPARE(loaded.layers.size(), p.layers.size());
        QVERIFY(!loaded.beatMarkers.isEmpty());
    }

    void testCompositorRendersFramesAndEffects() {
        MotionProject p = MotionProject::createDemoTrailer();
        Compositor comp;
        const QImage f1 = comp.renderFrame(p, 0.5, 640, 360, false);
        const QImage f2 = comp.renderFrame(p, 2.5, 640, 360, false);
        QCOMPARE(f1.size(), QSize(640, 360));
        QCOMPARE(f2.size(), QSize(640, 360));
        QVERIFY(f1 != f2);
        f2.save(QStringLiteral("/home/andrei15/Proiecte/Programe-Sursa/OmaMotion/build/preview_frame_2s5.png"));

        // Verify exact center isn't flat blank background (text + ring + glow rendered!)
        bool hasNonBg = false;
        const QRgb bg = p.backgroundColor.rgb();
        for (int y = 100; y < 260 && !hasNonBg; ++y) {
            for (int x = 100; x < 540; ++x) {
                if (f2.pixel(x, y) != bg) { hasNonBg = true; break; }
            }
        }
        QVERIFY2(hasNonBg, "Rendered demo frame should contain visible animated graphics!");

        // Alpha transparency check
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
        const QImage ck = applyChromaKey(img, QColor(0, 220, 0), 0.30, 0.08);
        QVERIFY(qAlpha(ck.pixel(5, 5)) < 20);
        QVERIFY(qAlpha(ck.pixel(50, 50)) > 230);

        const QImage autoCut = removeBackgroundAuto(img, 0.25, 0.08);
        QVERIFY(qAlpha(autoCut.pixel(2, 2)) < 30);
        QVERIFY(qAlpha(autoCut.pixel(50, 50)) > 200);
    }

    void testFantasiPromptParserAndProjectBuilder() {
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
        p.duration = 0.5;
        Compositor comp;
        VideoExporter exporter;

        // 1. MP4 H.264
        ExportSettings mp4;
        mp4.outputPath = dir.path() + QStringLiteral("/test.mp4");
        mp4.format = ExportFormat::Mp4H264;
        mp4.width = 640;
        mp4.height = 360;
        mp4.fps = 24;
        mp4.durationSec = 0.5;
        mp4.useVaapi = false; // deterministic offscreen test
        QString err;
        QVERIFY2(exporter.exportSync(mp4, [&](double t) { return comp.renderFrame(p, t, 640, 360, false); }, nullptr, &err), qPrintable(err));
        QVERIFY(QFileInfo(mp4.outputPath).size() > 1000);

        // 2. WebM Alpha
        ExportSettings webm = mp4;
        webm.outputPath = dir.path() + QStringLiteral("/test.webm");
        webm.format = ExportFormat::WebmAlpha;
        QVERIFY2(exporter.exportSync(webm, [&](double t) { return comp.renderFrame(p, t, 640, 360, true); }, nullptr, &err), qPrintable(err));
        QVERIFY(QFileInfo(webm.outputPath).size() > 1000);
    }

    void testMainWindowStartupAndLangToggle() {
        setLanguage(Lang::Ro);
        MainWindow w;
        w.resize(1440, 880);
        w.setPlayTime(2.5);
        w.show();
        QTest::qWait(120);
        const QPixmap shot = w.grab();
        QVERIFY(!shot.isNull());
        shot.save(QStringLiteral("/home/andrei15/Proiecte/Programe-Sursa/OmaMotion/build/omamotion_studio_ui.png"));
        QVERIFY(w.previewWidget() != nullptr);
        QVERIFY(w.timelineWidget() != nullptr);
        w.toggleLanguage();
        QVERIFY(!isRo());
        w.toggleLanguage();
        QVERIFY(isRo());
    }
};

QTEST_MAIN(OmaMotionTests)
#include "omamotion_tests.moc"
