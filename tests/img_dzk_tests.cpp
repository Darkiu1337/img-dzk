#include <QDir>
#include <QFile>
#include <QImage>
#include <QKeySequence>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>
#include <clocale>

#include <exiv2/exiv2.hpp>

#include "backend.h"
#include "config.h"
#include "imagedecoder.h"
#include "imageeditor.h"
#include "imageprovider.h"
#include "mediaformats.h"
#include "metadataextractor.h"
#include "mpvvideoitem.h"
#include "tabmanager.h"
#include "theme.h"

namespace {

bool writeTestPng(const QString &path, int w, int h, const QColor &fill,
                  const QMap<QString, QString> &textMeta = {}) {
    QImage img(w, h, QImage::Format_RGBA8888);
    img.fill(fill);
    for (auto it = textMeta.constBegin(); it != textMeta.constEnd(); ++it) {
        img.setText(it.key(), it.value());
    }
    return img.save(path, "PNG");
}

void triggerShortcut(QObject *root, const QString &seqText) {
    const QKeySequence target(seqText);
    for (QObject *obj : root->findChildren<QObject *>()) {
        if (qstrcmp(obj->metaObject()->className(), "QQuickShortcut") == 0
            && obj->property("enabled").toBool()
            && QKeySequence(obj->property("sequence").toString()) == target) {
            QMetaObject::invokeMethod(obj, "activated");
            return;
        }
    }
    QFAIL(qPrintable("Shortcut not found or disabled: " + seqText));
}

} // namespace

class ImgDzkTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        std::setlocale(LC_NUMERIC, "C");
    }

    void naturalSortingAndFormats() {
        QList<MediaEntry> entries;
        for (const char *rawName : {"page10.png", "page2.png", "page1.png", "Cover.jpg"}) {
            const QString name = QString::fromLatin1(rawName);
            MediaEntry e;
            e.fileName = name;
            e.path = "/tmp/" + name;
            e.suffix = QFileInfo(name).suffix().toLower();
            entries.append(e);
        }
        MediaFormats::sortEntries(entries, "name", true);
        QCOMPARE(entries[0].fileName, "Cover.jpg");
        QCOMPARE(entries[1].fileName, "page1.png");
        QCOMPARE(entries[2].fileName, "page2.png");
        QCOMPARE(entries[3].fileName, "page10.png");

        QVERIFY(MediaFormats::isSupportedExtension("webp"));
        QVERIFY(MediaFormats::isSupportedExtension("avif"));
        QVERIFY(MediaFormats::isSupportedExtension("jxl"));
        QVERIFY(MediaFormats::isSupportedExtension("heic"));
        QVERIFY(MediaFormats::isSupportedExtension("dng"));
        QVERIFY(MediaFormats::isSupportedExtension("mkv"));
        QVERIFY(MediaFormats::isSupportedExtension("mp4"));
        QVERIFY(!MediaFormats::isSupportedExtension("txt"));
        QCOMPARE(MediaFormats::formatAspectRatio(1920, 1080), "16:9");
        QCOMPARE(MediaFormats::formatDuration(125.0), "2:05");
    }

    void configRoundTripAndKeybinds() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString cfgPath = dir.path() + "/config.toml";

        {
            Config cfg(cfgPath);
            // Verify balanced [cache] defaults before mutating.
            QCOMPARE(cfg.fontFamily(), QString());
            QCOMPARE(cfg.imageCacheMb(), 512);
            QCOMPARE(cfg.preloadAhead(), 3);
            QCOMPARE(cfg.preloadBehind(), 2);
            QCOMPARE(cfg.thumbCacheMb(), 64);
            QCOMPARE(cfg.diskThumbCache(), true);

            cfg.setAutoScaleMode("fit_width");
            cfg.setPersistZoom(false);
            cfg.setPersistPan(false);
            cfg.setSeekStepSeconds(10);
            cfg.setVolumeStep(8);
            cfg.setFilmstripPinned(true);
            cfg.setFontFamily("Adwaita Sans");
            cfg.setImageCacheMb(1024);
            cfg.setPreloadAhead(5);
            cfg.setPreloadBehind(1);
            cfg.setThumbCacheMb(128);
            cfg.setDiskThumbCache(false);
            cfg.setKeybind("next_file", "Ctrl+N");
            QVERIFY(cfg.save());
        }

        Config loaded(cfgPath);
        QCOMPARE(loaded.autoScaleMode(), "fit_width");
        QCOMPARE(loaded.persistZoom(), false);
        QCOMPARE(loaded.persistPan(), false);
        QCOMPARE(loaded.seekStepSeconds(), 10);
        QCOMPARE(loaded.volumeStep(), 8);
        QCOMPARE(loaded.filmstripPinned(), true);
        QCOMPARE(loaded.fontFamily(), QStringLiteral("Adwaita Sans"));
        QCOMPARE(loaded.imageCacheMb(), 1024);
        QCOMPARE(loaded.preloadAhead(), 5);
        QCOMPARE(loaded.preloadBehind(), 1);
        QCOMPARE(loaded.thumbCacheMb(), 128);
        QCOMPARE(loaded.diskThumbCache(), false);
        QCOMPARE(loaded.keybind("next_file"), "Ctrl+N");
        QCOMPARE(loaded.keybind("prev_file"), "Ctrl+Left");

        loaded.resetDefaults();
        QCOMPARE(loaded.fontFamily(), QString());
    }

    void themeFontSelection() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Theme theme(dir.path() + "/omarchy-missing");
        QVERIFY(!theme.systemFont().isEmpty());
        QVERIFY(!theme.uiFont().isEmpty());
        QVERIFY(!theme.monoFont().isEmpty());
        const QStringList fonts = theme.availableFonts();
        QVERIFY(!fonts.isEmpty());
        QVERIFY(fonts.contains(theme.systemFont()));

        QSignalSpy spy(&theme, &Theme::changed);
        const QString custom = fonts.first();
        theme.setFontFamily(custom);
        QCOMPARE(theme.fontFamily(), custom);
        QCOMPARE(theme.uiFont(), custom);
        QVERIFY(spy.count() >= 1);

        theme.setFontFamily(QString());
        QCOMPARE(theme.fontFamily(), QString());
        QCOMPARE(theme.uiFont(), theme.systemFont());
    }

    void imageDecodingAndVideoThumb() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString pngPath = dir.path() + "/sample.png";
        const QString jpgPath = dir.path() + "/sample.jpg";
        const QString webpPath = dir.path() + "/sample.webp";
        const QString svgPath = dir.path() + "/sample.svg";
        QVERIFY(writeTestPng(pngPath, 160, 100, QColor(40, 120, 220)));

        QImage base(160, 100, QImage::Format_RGBA8888);
        base.fill(QColor(200, 90, 60));
        QVERIFY(base.save(jpgPath, "JPEG", 90));
        QVERIFY(base.save(webpPath, "WEBP", 90));

        QFile svgFile(svgPath);
        QVERIFY(svgFile.open(QIODevice::WriteOnly));
        svgFile.write("<svg xmlns='http://www.w3.org/2000/svg' width='64' height='64'>"
                      "<rect width='64' height='64' fill='#ff0066'/></svg>");
        svgFile.close();

        for (const QString &p : {pngPath, jpgPath, webpPath, svgPath}) {
            const DecodedImage dec = ImageDecoder::decode(p, true);
            QVERIFY2(!dec.image.isNull(), qPrintable("Failed to decode " + p + ": " + dec.error));
            QVERIFY(dec.image.width() > 0 && dec.image.height() > 0);
        }

        // Video thumbnail via libav if ffmpeg is available
        const QString ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (!ffmpeg.isEmpty()) {
            const QString mp4Path = dir.path() + "/clip.mp4";
            QProcess proc;
            proc.start(ffmpeg, {"-y", "-f", "lavfi", "-i", "color=c=blue:s=160x120:d=1",
                                "-c:v", "libx264", "-pix_fmt", "yuv420p", mp4Path});
            QVERIFY(proc.waitForFinished(10000));
            QCOMPARE(proc.exitCode(), 0);
            const VideoThumbResult vt = ImageDecoder::decodeVideoThumbnail(mp4Path, QSize(120, 90));
            QVERIFY2(!vt.image.isNull(), qPrintable(vt.error));
            QVERIFY(vt.durationSeconds > 0.5);
        }
    }

    void metadataExifPngChunksAndHistogram() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString pngPath = dir.path() + "/meta.png";
        QMap<QString, QString> text;
        text.insert("Software", "img-dzk-test");
        text.insert("Description", "A crisp test frame");
        QVERIFY(writeTestPng(pngPath, 128, 96, QColor(80, 160, 200), text));

        QImage img(pngPath);
        const auto pngSnap = MetadataExtractor::extractSync(pngPath, img, true);
        QCOMPARE(pngSnap.overview.value("dimensions").toString(), "128 × 96");
        QCOMPARE(pngSnap.overview.value("aspectRatio").toString(), "4:3");
        QCOMPARE(pngSnap.histR.size(), 256);
        QCOMPARE(pngSnap.histL.size(), 256);
        bool foundSoftware = false;
        for (const auto &v : pngSnap.textChunks) {
            const QVariantMap m = v.toMap();
            if (m.value("key").toString() == "Software" && m.value("value").toString() == "img-dzk-test")
                foundSoftware = true;
        }
        QVERIFY(foundSoftware);

        // Write EXIF tags with exiv2 into a JPEG and verify extraction
        const QString jpgPath = dir.path() + "/exif.jpg";
        QVERIFY(img.save(jpgPath, "JPEG", 92));
        auto exImg = Exiv2::ImageFactory::open(jpgPath.toStdString());
        exImg->readMetadata();
        exImg->exifData()["Exif.Image.Make"] = "TestCam";
        exImg->exifData()["Exif.Image.Model"] = "Model X";
        exImg->exifData()["Exif.Photo.ISOSpeedRatings"] = uint16_t(400);
        exImg->exifData()["Exif.Photo.FNumber"] = Exiv2::URational(28, 10);
        exImg->writeMetadata();

        const auto jpgSnap = MetadataExtractor::extractSync(jpgPath, img, true);
        QCOMPARE(jpgSnap.cameraSummary.value("make").toString(), "TestCam");
        QCOMPARE(jpgSnap.cameraSummary.value("model").toString(), "Model X");
        QCOMPARE(jpgSnap.cameraSummary.value("iso").toString(), "400");
        QCOMPARE(jpgSnap.cameraSummary.value("aperture").toString(), "f/2.8");
    }

    void imageEditorWorkflow() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.path() + "/edit.png";
        QVERIFY(writeTestPng(path, 200, 100, QColor(10, 200, 100)));

        ImageEditor editor;
        editor.setActiveFile(path);

        QVERIFY(editor.crop(10, 10, 80, 50));
        QVERIFY(editor.dirty());
        QCOMPARE(editor.imageWidth(), 80);
        QCOMPARE(editor.imageHeight(), 50);

        QVERIFY(editor.rotateCW());
        QCOMPARE(editor.imageWidth(), 50);
        QCOMPARE(editor.imageHeight(), 80);

        QVERIFY(editor.flipHorizontal());
        QVERIFY(editor.resize(100, 160));
        QCOMPARE(editor.imageWidth(), 100);
        QCOMPARE(editor.imageHeight(), 160);

        QVERIFY(editor.undo());
        QCOMPARE(editor.imageWidth(), 50);
        QCOMPARE(editor.imageHeight(), 80);

        QVERIFY(editor.redo());
        QCOMPARE(editor.imageWidth(), 100);
        QCOMPARE(editor.imageHeight(), 160);

        const QString savedPath = dir.path() + "/edit_out.png";
        QVERIFY(editor.save(savedPath));
        QVERIFY(!editor.dirty());
        QImage reloaded(savedPath);
        QCOMPARE(reloaded.size(), QSize(100, 160));

        // Verify cropToCopy writes sibling copies without modifying the original.
        ImageEditor copyEd;
        copyEd.setActiveFile(path);
        const QString copy1 = copyEd.cropToCopy(10, 10, 60, 40);
        const QString copy2 = copyEd.cropToCopy(20, 20, 50, 30);
        QCOMPARE(copy1, dir.path() + "/edit_crop.png");
        QCOMPARE(copy2, dir.path() + "/edit_crop_2.png");
        QVERIFY(!copyEd.dirty());
        QCOMPARE(QImage(path).size(), QSize(200, 100));
        QCOMPARE(QImage(copy1).size(), QSize(60, 40));
        QCOMPARE(QImage(copy2).size(), QSize(50, 30));
    }

    void smartTabsAndZoomPersistence() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folderA = dir.path() + "/folderA";
        const QString folderB = dir.path() + "/folderB";
        QDir().mkpath(folderA);
        QDir().mkpath(folderB);
        const QString a1 = folderA + "/01.png";
        const QString a2 = folderA + "/02.png";
        const QString b1 = folderB + "/01.png";
        QVERIFY(writeTestPng(a1, 100, 100, Qt::red));
        QVERIFY(writeTestPng(a2, 100, 100, Qt::green));
        QVERIFY(writeTestPng(b1, 100, 100, Qt::blue));

        TabManager tabs;
        auto r1 = tabs.openPath(a1);
        QCOMPARE(tabs.count(), 1);
        QCOMPARE(r1.first, 0);
        QCOMPARE(r1.second, 0);

        // Save user zoom/pan on tab 0
        tabs.activeTab()->zoom = 2.5;
        tabs.activeTab()->panX = 42.0;
        tabs.activeTab()->panY = -18.0;
        tabs.activeTab()->hasUserTransform = true;

        // Opening another file from same folder reuses tab 0 and keeps zoom/pan
        auto r2 = tabs.openPath(a2);
        QCOMPARE(tabs.count(), 1);
        QCOMPARE(r2.first, 0);
        QCOMPARE(r2.second, 1);
        QCOMPARE(tabs.activeTab()->zoom, 2.5);
        QCOMPARE(tabs.activeTab()->panX, 42.0);

        // Opening a file from a different folder opens tab 1
        auto r3 = tabs.openPath(b1);
        QCOMPARE(tabs.count(), 2);
        QCOMPARE(r3.first, 1);
        QCOMPARE(tabs.activeTabIndex(), 1);

        // Switching back to a1 jumps to tab 0
        auto r4 = tabs.openPath(a1);
        QCOMPARE(tabs.count(), 2);
        QCOMPARE(r4.first, 0);
        QCOMPARE(r4.second, 0);

        // Sidebar clicks (file or folder) must reset zoom/pan/hasUserTransform.
        Config cfg(dir.path() + "/cfg.toml");
        Backend backend(&cfg, nullptr);
        backend.openPath(a1);
        backend.setViewTransform(3.0, 120.0, -80.0, true);
        QVERIFY(backend.hasUserTransform());
        backend.openFileFromTree(a2);
        QVERIFY(!backend.hasUserTransform());
        QCOMPARE(backend.zoom(), 1.0);
        QCOMPARE(backend.panX(), 0.0);
        QCOMPARE(backend.panY(), 0.0);

        // Zoom in tab A, open tab B, zoom in tab B, then switch back to A via openFolderFromTree
        backend.setViewTransform(2.5, 40.0, -20.0, true);
        backend.openFolderFromTree(folderB, true);
        backend.setViewTransform(4.0, 10.0, 15.0, true);
        QVERIFY(backend.hasUserTransform());
        backend.openFolderFromTree(folderA, false);
        QVERIFY(!backend.hasUserTransform());
        QCOMPARE(backend.zoom(), 1.0);
        QCOMPARE(backend.panX(), 0.0);
        QCOMPARE(backend.panY(), 0.0);
    }

    void qmlLoadsCleanlyAndShortcutsWork() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString img1 = dir.path() + "/1.png";
        const QString img2 = dir.path() + "/2.png";
        QVERIFY(writeTestPng(img1, 320, 200, Qt::darkCyan));
        QVERIFY(writeTestPng(img2, 320, 200, Qt::darkMagenta));

        QQuickStyle::setStyle("Basic");
        qmlRegisterType<MpvVideoItem>("ImgDzk", 1, 0, "MpvVideoItem");

        Theme theme(dir.path() + "/omarchy-missing");
        Config config(dir.path() + "/config.toml");
        auto *mediaProvider = new MediaImageProvider();
        auto *thumbProvider = new ThumbImageProvider();
        Backend backend(&config, mediaProvider, thumbProvider);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &errs) {
            for (const auto &e : errs)
                warnings.append(e.toString());
        });

        engine.addImageProvider("media", mediaProvider);
        engine.addImageProvider("thumb", thumbProvider);
        engine.addImageProvider("icon", new IconImageProvider());
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("config", &config);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("tabsModel", backend.tabs());
        engine.rootContext()->setContextProperty("folderTree", backend.folderTree());
        engine.rootContext()->setContextProperty("metadata", backend.metadata());
        engine.rootContext()->setContextProperty("editor", backend.editor());

        engine.load(QUrl("qrc:/qml/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        QVERIFY2(warnings.isEmpty(), qPrintable("QML warnings:\n" + warnings.join('\n')));

        QObject *root = engine.rootObjects().constFirst();
        backend.openPath(img1);
        QCOMPARE(backend.currentFileName(), "1.png");

        triggerShortcut(root, "Ctrl+Right");
        QCOMPARE(backend.currentFileName(), "2.png");

        triggerShortcut(root, "I");
        QVERIFY(config.showInfoSidebar());

        triggerShortcut(root, "T");
        QVERIFY(config.showFolderTree());

        triggerShortcut(root, "Z");
        QVERIFY(!config.persistZoom());

        triggerShortcut(root, "B");
        QVERIFY(!config.showFilmstrip());

        // Verify Ctrl+Scroll zooms while cropMode is active.
        auto *win = qobject_cast<QQuickWindow *>(root);
        QVERIFY(win);
        auto *canvas = root->findChild<QObject *>("canvas");
        QVERIFY(canvas);
        QTRY_VERIFY(canvas->property("mediaWidth").toInt() > 0);
        triggerShortcut(root, "C");
        QVERIFY(canvas->property("cropMode").toBool());
        const double zoomBefore = canvas->property("zoom").toDouble();
        const QPointF center(win->width() / 2.0, win->height() / 2.0);
        QWheelEvent wheel(center, win->mapToGlobal(center), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(win, &wheel);
        QVERIFY2(canvas->property("zoom").toDouble() > zoomBefore,
                 qPrintable(QString("Expected zoom > %1, got %2")
                                .arg(zoomBefore)
                                .arg(canvas->property("zoom").toDouble())));
        triggerShortcut(root, "C");
        QVERIFY(!canvas->property("cropMode").toBool());

        // Verify sort popup opens when clicking the Name sort button.
        auto *sortBtn = root->findChild<QObject *>("sortBtn");
        auto *sortPopup = root->findChild<QObject *>("sortPopup");
        QVERIFY(sortBtn);
        QVERIFY(sortPopup);
        QVERIFY(!sortPopup->property("opened").toBool());
        QMetaObject::invokeMethod(sortBtn, "clicked");
        QVERIFY(sortPopup->property("opened").toBool());
        QMetaObject::invokeMethod(sortPopup, "close");
        QVERIFY(!sortPopup->property("opened").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable("Runtime QML warnings:\n" + warnings.join('\n')));
    }

    void asyncRecursiveScanAndHiddenSkip() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString nested = dir.path() + "/albums/trip";
        const QString cacheDir = dir.path() + "/.cache";
        const QString nodeModules = dir.path() + "/node_modules/pkg";
        QDir().mkpath(nested);
        QDir().mkpath(cacheDir);
        QDir().mkpath(nodeModules);

        QVERIFY(writeTestPng(dir.path() + "/root.png", 32, 32, Qt::red));
        QVERIFY(writeTestPng(nested + "/photo.png", 32, 32, Qt::green));
        QVERIFY(writeTestPng(cacheDir + "/cached.png", 32, 32, Qt::blue));
        QVERIFY(writeTestPng(nodeModules + "/icon.png", 32, 32, Qt::yellow));

        FolderListModel model;
        QSignalSpy reloadedSpy(&model, &FolderListModel::reloaded);
        model.loadFolder(dir.path(), "name", true, true);
        QVERIFY(model.scanning());
        QVERIFY(reloadedSpy.wait(5000));
        QVERIFY(!model.scanning());
        QCOMPARE(model.count(), 2);

        QStringList names;
        for (int i = 0; i < model.count(); ++i)
            names.append(model.fileNameAt(i));
        QVERIFY(names.contains("root.png"));
        QVERIFY(names.contains("photo.png"));
        QVERIFY(!names.contains("cached.png"));
        QVERIFY(!names.contains("icon.png"));

        // Verify cancelScan() cleanly stops an in-flight scan without hanging.
        model.loadFolder(dir.path(), "name", true, true);
        model.cancelScan();
        QVERIFY(!model.scanning());

        // Verify recursive mode keeps files in the same folder contiguous, ordered naturally.
        QTemporaryDir grpDir;
        QVERIFY(grpDir.isValid());
        QDir().mkpath(grpDir.path() + "/ch1");
        QDir().mkpath(grpDir.path() + "/ch2");
        QDir().mkpath(grpDir.path() + "/ch10");
        QVERIFY(writeTestPng(grpDir.path() + "/z_root.png", 16, 16, Qt::white));
        QVERIFY(writeTestPng(grpDir.path() + "/ch1/02.png", 16, 16, Qt::red));
        QVERIFY(writeTestPng(grpDir.path() + "/ch1/01.png", 16, 16, Qt::red));
        QVERIFY(writeTestPng(grpDir.path() + "/ch2/02.png", 16, 16, Qt::green));
        QVERIFY(writeTestPng(grpDir.path() + "/ch2/01.png", 16, 16, Qt::green));
        QVERIFY(writeTestPng(grpDir.path() + "/ch10/01.png", 16, 16, Qt::blue));

        FolderListModel grpModel;
        QSignalSpy grpSpy(&grpModel, &FolderListModel::reloaded);
        grpModel.loadFolder(grpDir.path(), "name", true, true);
        QVERIFY(grpSpy.wait(5000));

        QStringList relOrder;
        const QString base = QFileInfo(grpDir.path()).canonicalFilePath() + "/";
        for (int i = 0; i < grpModel.count(); ++i)
            relOrder.append(grpModel.pathAt(i).mid(base.size()));

        const QStringList expected{
            "z_root.png", "ch1/01.png", "ch1/02.png", "ch2/01.png", "ch2/02.png", "ch10/01.png"
        };
        QCOMPARE(relOrder, expected);
    }

    void folderTreeDefaultsToHomeAndListsFiles() {
        FolderTreeModel defaultTree;
        QCOMPARE(defaultTree.rootPath(), QDir::cleanPath(QDir::homePath()));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString subDir = dir.path() + "/comics";
        QDir().mkpath(subDir);
        const QString imgPath = subDir + "/page1.png";
        const QString vidPath = subDir + "/clip.mp4";
        const QString txtPath = dir.path() + "/notes.txt";
        QVERIFY(writeTestPng(imgPath, 32, 32, Qt::red));
        QFile vf(vidPath);
        QVERIFY(vf.open(QIODevice::WriteOnly));
        vf.write("stub");
        vf.close();
        QFile tf(txtPath);
        QVERIFY(tf.open(QIODevice::WriteOnly));
        tf.write("ignore me");
        tf.close();

        FolderTreeModel tree;
        tree.setRootPath(dir.path());
        const int subRow = tree.rowOfPath(subDir);
        QVERIFY(subRow >= 0);
        // Unsupported .txt file must not appear in tree.
        QCOMPARE(tree.rowOfPath(txtPath), -1);

        // browseTo expands without setting activeFile.
        tree.browseTo(subDir, false);
        QVERIFY(tree.activeFile().isEmpty());
        QVERIFY(tree.rowOfPath(imgPath) >= 0);
        QVERIFY(tree.rowOfPath(vidPath) >= 0);

        // revealPath highlights the exact file.
        tree.revealPath(imgPath);
        QCOMPARE(tree.activeFile(), QDir::cleanPath(imgPath));
        QCOMPARE(tree.activeFolder(), QDir::cleanPath(subDir));

        const int imgRow = tree.rowOfPath(imgPath);
        QVERIFY(imgRow >= 0);
        QVERIFY(tree.data(tree.index(imgRow), FolderTreeModel::IsActiveFileRole).toBool());
        QVERIFY(!tree.data(tree.index(imgRow), FolderTreeModel::IsDirRole).toBool());
        QVERIFY(!tree.data(tree.index(imgRow), FolderTreeModel::SizeTextRole).toString().isEmpty());
        QVERIFY(!tree.data(tree.index(imgRow), FolderTreeModel::CreatedTextRole).toString().isEmpty());
        QVERIFY(tree.data(tree.index(imgRow), FolderTreeModel::ThumbUrlRole).toString().startsWith("image://thumb/"));
        const int dirRow = tree.rowOfPath(subDir);
        QVERIFY(dirRow >= 0);
        QVERIFY(tree.data(tree.index(dirRow), FolderTreeModel::ThumbUrlRole).toString().isEmpty());

        // Sorting by size descending orders the larger PNG before the 4-byte MP4 stub.
        tree.setSortOptions("size", false);
        QVERIFY(tree.rowOfPath(imgPath) < tree.rowOfPath(vidPath));
        tree.setSortOptions("size", true);
        QVERIFY(tree.rowOfPath(vidPath) < tree.rowOfPath(imgPath));

        // toggleExpand collapses/re-expands the subfolder surgically without full reset.
        const int collapseRow = tree.rowOfPath(subDir);
        QSignalSpy resetSpy(&tree, &QAbstractItemModel::modelReset);
        tree.toggleExpand(collapseRow);
        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(tree.rowOfPath(imgPath), -1);
        tree.toggleExpand(collapseRow);
        QCOMPARE(resetSpy.count(), 0);
        QVERIFY(tree.rowOfPath(imgPath) >= 0);

        // IconImageProvider renders and caches crisp vector icons.
        IconImageProvider icons;
        QSize iconSz;
        const QImage ic1 = icons.requestImage("folder/28/e4e4e7", &iconSz, QSize(28, 28));
        QVERIFY(!ic1.isNull());
        QCOMPARE(ic1.size(), QSize(28, 28));
        QCOMPARE(iconSz, QSize(28, 28));
        const QImage ic2 = icons.requestImage("folder/28/e4e4e7", &iconSz, QSize(28, 28));
        QVERIFY(!ic2.isNull());
    }

    void cacheSettingsAndPrefetchDeduplication() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString imgPath = dir.path() + "/dedup.png";
        QVERIFY(writeTestPng(imgPath, 160, 120, Qt::darkGreen));

        MediaImageProvider media;
        QCOMPARE(media.maxCacheMb(), 512);
        media.setMaxCacheMb(256);
        QCOMPARE(media.maxCacheMb(), 256);

        // Start a prefetch and immediately request the same image twice; all waiters must complete.
        media.prefetch({imgPath});
        const QString id = "0-0/" + QString::fromUtf8(QUrl::toPercentEncoding(imgPath));
        QQuickImageResponse *r1 = media.requestImageResponse(id, QSize());
        QQuickImageResponse *r2 = media.requestImageResponse(id, QSize());
        QSignalSpy s1(r1, &QQuickImageResponse::finished);
        QSignalSpy s2(r2, &QQuickImageResponse::finished);
        QTRY_VERIFY_WITH_TIMEOUT(s1.count() == 1 && s2.count() == 1, 5000);
        QVERIFY(r1->errorString().isEmpty());
        QVERIFY(r2->errorString().isEmpty());
        auto *tf1 = r1->textureFactory();
        auto *tf2 = r2->textureFactory();
        QVERIFY(tf1 && tf1->image().size() == QSize(160, 120));
        QVERIFY(tf2 && tf2->image().size() == QSize(160, 120));
        delete tf1;
        delete tf2;
        delete r1;
        delete r2;
        QVERIFY(media.cacheUsageKb() > 0);

        // Disabling image cache clears and prevents caching.
        media.setMaxCacheMb(0);
        QCOMPARE(media.cacheUsageKb(), 0);
        media.prefetch({imgPath});
        QCOMPARE(media.cacheUsageKb(), 0);

        // ThumbImageProvider disk cache toggle and clear.
        ThumbImageProvider thumbs;
        thumbs.setMaxCacheMb(32);
        QCOMPARE(thumbs.maxCacheMb(), 32);
        thumbs.setDiskCacheEnabled(false);
        QCOMPARE(thumbs.diskCacheEnabled(), false);
        thumbs.clearDiskCache();
        QString thumbId = "999/" + QString::fromUtf8(QUrl::toPercentEncoding(imgPath));
        QQuickImageResponse *tr1 = thumbs.requestImageResponse(thumbId, QSize(120, 90));
        QSignalSpy ts1(tr1, &QQuickImageResponse::finished);
        QTRY_VERIFY_WITH_TIMEOUT(ts1.count() == 1, 5000);
        QVERIFY(!QFileInfo::exists(ThumbImageProvider::diskCachePath(imgPath, "999")));
        delete tr1;
    }
};

QTEST_MAIN(ImgDzkTests)
#include "img_dzk_tests.moc"
