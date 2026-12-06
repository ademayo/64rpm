// SPDX-License-Identifier: MIT
#include "project.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QStringList>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <utility>
#include <QTextStream>

bool Project::load(const QString &path, QString *error)
{
    dir = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    QFile f(QDir(dir).filePath("release.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open %1").arg(f.fileName());
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error) *error = QStringLiteral("release.json: %1").arg(pe.errorString());
        return false;
    }
    root = doc.object();

    const QJsonObject meta = root.value("metadata").toObject();
    kind = root.value("kind").toString("single");
    title = meta.value("title").toString();
    artist = meta.value("artist").toString();
    genre = meta.value("genre").toString();
    description = meta.value("description").toString();
    year = meta.value("year").toInt(QDate::currentDate().year());

    credits.clear();
    for (const auto &v : meta.value("credits").toArray()) {
        const QJsonObject o = v.toObject();
        credits.append({o.value("role").toString(), o.value("name").toString()});
    }

    cover = root.value("artwork").toObject().value("cover").toString();
    theme = root.value("theme").toObject();
    build = root.value("build").toObject();

    tracks.clear();
    for (const auto &v : root.value("tracks").toArray()) {
        const QJsonObject o = v.toObject();
        Track t;
        t.title = o.value("title").toString();
        t.audio = o.value("audio").toString();
        t.lyrics = o.value("lyrics").toString();
        t.artwork = o.value("artwork").toString();
        t.raw = o;
        if (!t.lyrics.isEmpty()) {
            QFile lf(absPath(t.lyrics));
            if (lf.open(QIODevice::ReadOnly)) t.lyricsText = QString::fromUtf8(lf.readAll());
        }
        tracks.append(t);
    }

    notes.clear();
    for (const auto &v : root.value("notes").toArray()) {
        const QJsonObject o = v.toObject();
        Note n;
        n.title = o.value("title").toString();
        n.text = o.value("text").toString();
        n.image = o.value("image").toString();
        n.raw = o;
        // Older manifests stored the body as a path to a text file.
        if (!n.text.isEmpty() && !n.text.contains(QLatin1Char('\n'))) {
            const QString path = absPath(n.text);
            QFile tf(path);
            if (QFileInfo::exists(path) && tf.open(QIODevice::ReadOnly))
                n.text = QString::fromUtf8(tf.readAll());
        }
        notes.append(n);
    }

    extras.clear();
    for (const auto &v : root.value("extras").toArray()) {
        const QJsonObject o = v.toObject();
        Extra e;
        e.id = o.value("id").toString();
        e.title = o.value("title").toString();
        e.type = o.value("type").toString("app");
        e.source = o.value("source").toString();
        e.icon = o.value("icon").toString();
        for (const auto &a : o.value("assets").toArray())
            e.assets.append(a.toString());
        e.raw = o;
        extras.append(e);
    }
    return true;
}

bool Project::save(QString *error)
{
    QJsonObject out = root;
    out["version"] = 1;
    out["kind"] = kind;

    QJsonObject meta = out.value("metadata").toObject();
    meta["title"] = title;
    meta["artist"] = artist;
    meta["year"] = year;
    if (!genre.isEmpty()) meta["genre"] = genre;
    else meta.remove("genre");
    if (!description.isEmpty()) meta["description"] = description;
    else meta.remove("description");
    QJsonArray creditArray;
    for (const Credit &c : credits) {
        if (c.role.isEmpty() && c.name.isEmpty()) continue;
        creditArray.append(QJsonObject{{"role", c.role}, {"name", c.name}});
    }
    if (!creditArray.isEmpty()) meta["credits"] = creditArray;
    else meta.remove("credits");
    out["metadata"] = meta;

    QJsonObject art = out.value("artwork").toObject();
    if (!cover.isEmpty()) art["cover"] = cover;
    else art.remove("cover");
    out["artwork"] = art;

    QDir d(dir);
    const QString lyricsDir = d.filePath("lyrics");
    QDir().mkpath(lyricsDir);

    QJsonArray trackArray;
    for (int i = 0; i < tracks.size(); ++i) {
        Track &t = tracks[i];
        QJsonObject o = t.raw;
        o["title"] = t.title;
        if (!t.audio.isEmpty()) o["audio"] = t.audio;
        else o.remove("audio");
        if (!t.artwork.isEmpty()) o["artwork"] = t.artwork;
        else o.remove("artwork");

        if (!t.lyricsText.isEmpty()) {
            if (t.lyrics.isEmpty())
                t.lyrics = QStringLiteral("lyrics/track%1.lrc").arg(i + 1, 2, 10, QLatin1Char('0'));
            QSaveFile lf(absPath(t.lyrics));
            if (!lf.open(QIODevice::WriteOnly) || lf.write(t.lyricsText.toUtf8()) < 0 || !lf.commit()) {
                if (error) *error = QStringLiteral("Cannot write %1").arg(t.lyrics);
                return false;
            }
            o["lyrics"] = t.lyrics;
        } else {
            if (!t.lyrics.isEmpty() && QFile::exists(absPath(t.lyrics))) QFile::remove(absPath(t.lyrics));
            t.lyrics.clear();
            o.remove("lyrics");
        }
        t.raw = o;
        trackArray.append(o);
    }
    out["tracks"] = trackArray;

    QJsonArray noteArray;
    for (Note &n : notes) {
        QJsonObject o = n.raw;
        if (!n.title.isEmpty()) o["title"] = n.title;
        else o.remove("title");
        if (!n.text.isEmpty()) o["text"] = n.text;
        else o.remove("text");
        if (!n.image.isEmpty()) o["image"] = n.image;
        else o.remove("image");
        n.raw = o;
        noteArray.append(o);
    }
    out["notes"] = noteArray;

    QJsonArray extraArray;
    for (Extra &e : extras) {
        QJsonObject o = e.raw;
        o["id"] = e.id;
        o["title"] = e.title;
        o["type"] = e.type;
        if (!e.source.isEmpty()) o["source"] = e.source;
        else o.remove("source");
        if (!e.icon.isEmpty()) o["icon"] = e.icon;
        else o.remove("icon");
        if (!e.assets.isEmpty()) {
            QJsonArray assetArray;
            for (const QString &a : e.assets)
                assetArray.append(a);
            o["assets"] = assetArray;
        } else {
            o.remove("assets");
        }
        e.raw = o;
        extraArray.append(o);
    }
    out["extras"] = extraArray;

    if (!theme.isEmpty()) out["theme"] = theme;
    QJsonObject b = build;
    QString resolution = b.value("resolution").toString();
    if (resolution != QStringLiteral("640x480")) resolution = QStringLiteral("320x240");
    b["resolution"] = resolution;
    if (b.value("romName").toString().isEmpty()) b["romName"] = romName();
    if (b.value("region").toString().isEmpty()) b["region"] = "ntsc";
    build = b;
    out["build"] = std::move(b);

    QSaveFile f(d.filePath("release.json"));
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Cannot write release.json");
        return false;
    }
    f.write(QJsonDocument(out).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error) *error = QStringLiteral("Cannot commit release.json");
        return false;
    }
    root = std::move(out);
    return true;
}

QString Project::absPath(const QString &rel) const
{
    if (rel.isEmpty()) return QString();
    const QFileInfo fi(rel);
    return fi.isAbsolute() ? fi.absoluteFilePath() : QDir(dir).filePath(rel);
}

QString Project::relPath(const QString &abs) const
{
    if (abs.isEmpty()) return QString();
    return QDir(dir).relativeFilePath(QFileInfo(abs).absoluteFilePath());
}

QString Project::romName() const
{
    QString name = build.value("romName").toString();
    if (name.isEmpty()) name = title;
    name = sanitizeName(name);
    return name.isEmpty() ? QStringLiteral("release") : name;
}

QString Project::sanitizeName(const QString &name)
{
    QString out = name;
    out.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]+")), QString());
    return out;
}

QString Project::discoverRepoRoot()
{
    const QByteArray env = qgetenv("RPM64_ROOT");
    if (!env.isEmpty()) {
        const QString p = QString::fromLocal8Bit(env);
        if (QFileInfo::exists(p + "/runtime/Makefile")) return p;
    }
    QDir d(QCoreApplication::applicationDirPath());
    QStringList candidates = {
        d.filePath(QStringLiteral("engine")),
        d.filePath(QStringLiteral("../share/64rpm/engine")),
        d.filePath(QStringLiteral("../resources/engine")),
    };
    for (const QString &c : candidates) {
        const QString path = QDir(c).absolutePath();
        if (QFileInfo::exists(path + "/runtime/Makefile") && QFileInfo::exists(path + "/tools/pack.py"))
            return path;
    }
    for (int i = 0; i < 8; ++i) {
        if (QFileInfo::exists(d.filePath("runtime/Makefile")) &&
            QFileInfo::exists(d.filePath("tools/pack.py")))
            return d.absolutePath();
        if (!d.cdUp()) break;
    }
    return QString();
}
