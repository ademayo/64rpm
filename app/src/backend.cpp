// SPDX-License-Identifier: MIT
#include "backend.h"

#include <QCoreApplication>
#include <QDate>
#include <QDesktopServices>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QDirIterator>
#include <QHash>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryFile>
#include <QUrl>
#include <QDataStream>
#include <cmath>
#include <utility>
#include <algorithm>
#include <cstdio>
#include <cstring>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

TrackListModel::TrackListModel(Project *project, QObject *parent)
    : QAbstractListModel(parent), m_project(project)
{
}

int TrackListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_project->tracks.size());
}

QVariant TrackListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_project->tracks.size()) return {};
    const Track &t = m_project->tracks[index.row()];
    switch (role) {
    case TitleRole: return t.title;
    case AudioRole: return t.audio;
    case ArtworkRole: return t.artwork;
    case DurationRole: return t.duration;
    case AudioPathRole: return m_project->absPath(t.audio);
    case ArtPathRole: return m_project->absPath(t.artwork);
    case LyricsRole: return t.lyricsText;
    default: return {};
    }
}

QHash<int, QByteArray> TrackListModel::roleNames() const
{
    return {
        {TitleRole, "title"},
        {AudioRole, "audio"},
        {ArtworkRole, "artwork"},
        {DurationRole, "duration"},
        {AudioPathRole, "audiopath"},
        {ArtPathRole, "artpath"},
        {LyricsRole, "lyrics"},
    };
}

void TrackListModel::reload()
{
    beginResetModel();
    endResetModel();
}

void TrackListModel::notify(int row)
{
    if (row < 0 || row >= m_project->tracks.size()) return;
    emit dataChanged(index(row), index(row));
}

static const char *kAresDefault = "ares --system \"Nintendo 64\" --no-file-prompt \"{rom}\"";

struct AudioTags {
    QString title;
    QString artist;
    QString album;
    QString genre;
    QString date;
    int track = 0;
};

static AudioTags readAudioTags(const QString &path);

// Formats the editor can hand to ffmpeg for decoding. pack.py only accepts
// WAV, so every import lands in the project as a WAV.
static const QStringList &audioExtensions()
{
    static const QStringList exts = {
        QStringLiteral("wav"),
        QStringLiteral("flac"),
        QStringLiteral("mp3"),
        QStringLiteral("ogg"),
        QStringLiteral("oga"),
        QStringLiteral("opus"),
        QStringLiteral("m4a"),
        QStringLiteral("aac"),
        QStringLiteral("aiff"),
        QStringLiteral("aif"),
        QStringLiteral("wma"),
        QStringLiteral("alac"),
        QStringLiteral("ape"),
        QStringLiteral("wv"),
        QStringLiteral("mka"),
        QStringLiteral("mp2"),
    };
    return exts;
}

static bool isAudioFile(const QString &path)
{
    return audioExtensions().contains(QFileInfo(path).suffix().toLower());
}

// QML can hand a list<url> to a QVariantList parameter with each URL nested in
// another QVariant (seen with Qt 6.8's quick dialogs), so unwrap before use.
static QString localPathFromVariant(const QVariant &value)
{
    QVariant v = value;
    while (v.metaType().id() == QMetaType::QVariant)
        v = v.value<QVariant>();
    const QUrl url = v.toUrl();
    if (url.isLocalFile()) return url.toLocalFile();
    const QString text = v.toString();
    const QUrl fromText(text);
    return fromText.isLocalFile() ? fromText.toLocalFile() : text;
}

QString Backend::audioFilters() const
{
    QStringList patterns;
    for (const QString &ext : audioExtensions()) {
        patterns << QStringLiteral("*.") + ext;
        patterns << QStringLiteral("*.") + ext.toUpper();
    }
    return QStringLiteral("Audio (%1)").arg(patterns.join(QLatin1Char(' ')));
}

Backend::Backend(QObject *parent)
    : QObject(parent), m_model(new TrackListModel(&m_project, this)), m_build(new QProcess(this))
{
    m_build->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_build, &QProcess::readyReadStandardOutput, this, [this] {
        appendLog(QString::fromLocal8Bit(m_build->readAllStandardOutput()));
    });
    connect(m_build, &QProcess::readyReadStandardError, this, [this] {
        appendLog(QString::fromLocal8Bit(m_build->readAllStandardError()));
    });
    connect(m_build, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        appendLog(QStringLiteral("\n[docker exited %1]\n").arg(code));
        const bool ok = status == QProcess::NormalExit && code == 0;
        if (m_imageBuild) finishImageBuild(ok);
        else finishBuild(ok);
    });
    connect(m_build, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        if (!m_busy || m_buildSignaled) return;
        appendLog(QStringLiteral("docker: %1\n").arg(m_build->errorString()));
        if (m_imageBuild) finishImageBuild(false);
        else finishBuild(false);
    });

    loadSettings();

    QSettings s;
    const QString lastBundle = s.value(QStringLiteral("lastBundle")).toString();
    if (!lastBundle.isEmpty() && QFileInfo::exists(lastBundle)) {
        openBundle(QUrl::fromLocalFile(lastBundle));
    } else {
        const QString last = s.value(QStringLiteral("lastProject")).toString();
        if (!last.isEmpty() && QFileInfo::exists(QDir(last).filePath("release.json"))) {
            Project p;
            QString error;
            if (p.load(last, &error)) {
                m_project = std::move(p);
                m_currentTrack = m_project.tracks.isEmpty() ? -1 : 0;
                m_dirty = false;
                refreshDurations();
                m_model->reload();
                m_lastRom = QDir(m_project.dir).filePath("dist/" + m_project.romName() + ".z64");
                if (!QFileInfo::exists(m_lastRom)) m_lastRom.clear();
            }
        }
    }
}

QString Backend::version() const
{
    return QCoreApplication::applicationVersion();
}

QString Backend::projectName() const
{
    if (!m_project.title.isEmpty()) return m_project.title;
    if (!m_project.dir.isEmpty()) return QFileInfo(m_project.dir).fileName();
    return QStringLiteral("Untitled");
}

QString Backend::romName() const
{
    return m_project.build.value(QStringLiteral("romName")).toString();
}

QString Backend::resolution() const
{
    return m_project.build.value(QStringLiteral("resolution")).toString(QStringLiteral("320x240"));
}

QUrl Backend::coverUrl() const
{
    const QString path = m_project.absPath(m_project.cover);
    return path.isEmpty() || !QFileInfo::exists(path) ? QUrl() : QUrl::fromLocalFile(path);
}

QVariantList Backend::credits() const
{
    QVariantList out;
    for (const Credit &c : m_project.credits)
        out.append(QVariantMap{{"role", c.role}, {"name", c.name}});
    return out;
}

QVariantList Backend::notes() const
{
    QVariantList out;
    for (const Note &n : m_project.notes) {
        const QString path = m_project.absPath(n.image);
        const QUrl url = path.isEmpty() || !QFileInfo::exists(path) ? QUrl() : QUrl::fromLocalFile(path);
        out.append(QVariantMap{
            {"title", n.title},
            {"text", n.text},
            {"image", n.image},
            {"imageurl", url},
        });
    }
    return out;
}

QVariantList Backend::extras() const
{
    QVariantList out;
    for (const Extra &e : m_project.extras) {
        const QString iconPath = m_project.absPath(e.icon);
        const QUrl iconUrl = iconPath.isEmpty() || !QFileInfo::exists(iconPath)
                                 ? QUrl()
                                 : QUrl::fromLocalFile(iconPath);
        QVariantList assets;
        for (const QString &a : e.assets)
            assets.append(a);
        out.append(QVariantMap{
            {"id", e.id},
            {"title", e.title},
            {"type", e.type},
            {"source", e.source},
            {"icon", e.icon},
            {"iconurl", iconUrl},
            {"assets", assets},
        });
    }
    return out;
}

QString Backend::themeBg() const
{
    return m_project.theme.value(QStringLiteral("bg")).toString(QStringLiteral("#101014"));
}

QString Backend::themeFg() const
{
    return m_project.theme.value(QStringLiteral("fg")).toString(QStringLiteral("#f2f2f2"));
}

QString Backend::themeAccent() const
{
    return m_project.theme.value(QStringLiteral("accent")).toString(QStringLiteral("#ff3b30"));
}

Track *Backend::current()
{
    if (m_currentTrack < 0 || m_currentTrack >= m_project.tracks.size()) return nullptr;
    return &m_project.tracks[m_currentTrack];
}

const Track *Backend::current() const
{
    if (m_currentTrack < 0 || m_currentTrack >= m_project.tracks.size()) return nullptr;
    return &m_project.tracks[m_currentTrack];
}

QString Backend::trackTitle() const
{
    const Track *t = current();
    return t ? t->title : QString();
}
QString Backend::trackAudio() const
{
    const Track *t = current();
    return t ? t->audio : QString();
}
QString Backend::trackArtwork() const
{
    const Track *t = current();
    return t ? t->artwork : QString();
}
QString Backend::trackDuration() const
{
    const Track *t = current();
    return t ? t->duration : QString();
}
QString Backend::trackLyrics() const
{
    const Track *t = current();
    return t ? t->lyricsText : QString();
}

QUrl Backend::trackArtUrl() const
{
    const Track *t = current();
    if (!t) return QUrl();
    const QString path = m_project.absPath(t->artwork);
    return path.isEmpty() || !QFileInfo::exists(path) ? QUrl() : QUrl::fromLocalFile(path);
}

static bool validColor(const QString &value)
{
    static const QRegularExpression re(QStringLiteral("^#([0-9a-fA-F]{6}|[0-9a-fA-F]{8})$"));
    return re.match(value).hasMatch();
}

QString Backend::trackPreset() const
{
    const Track *t = current();
    if (!t) return QStringLiteral("bars");
    return t->raw.value(QStringLiteral("visualizer"))
        .toObject()
        .value(QStringLiteral("preset"))
        .toString(QStringLiteral("bars"));
}

static QString trackPaletteColor(const Track *t, int index, const QString &fallback)
{
    if (!t) return fallback;
    const QJsonArray palette =
        t->raw.value(QStringLiteral("visualizer")).toObject().value(QStringLiteral("palette")).toArray();
    if (index >= 0 && index < palette.size()) return palette.at(index).toString(fallback);
    return fallback;
}

QString Backend::trackColor1() const
{
    return trackPaletteColor(current(), 0, QStringLiteral("#ff3b30"));
}

QString Backend::trackColor2() const
{
    return trackPaletteColor(current(), 1, QStringLiteral("#0a84ff"));
}

QString Backend::trackPlugin() const
{
    const Track *t = current();
    if (!t) return QString();
    return t->raw.value(QStringLiteral("visualizer")).toObject().value(QStringLiteral("plugin")).toString();
}

void Backend::markDirty()
{
    if (m_dirty) return;
    m_dirty = true;
    emit dirtyChanged();
}

void Backend::setStatus(const QString &message)
{
    if (m_status == message) return;
    m_status = message;
    emit statusMessageChanged();
}

void Backend::fail(const QString &message)
{
    if (m_batch) std::fprintf(stderr, "error: %s\n", message.toLocal8Bit().constData());
    setStatus(message);
    emit errorOccurred(message);
}

void Backend::setDarkMode(bool value)
{
    if (m_darkMode == value) return;
    m_darkMode = value;
    QSettings().setValue(QStringLiteral("darkMode"), value);
    emit darkModeChanged();
}

void Backend::setKind(const QString &value)
{
    if (m_project.kind == value) return;
    m_project.kind = value;
    markDirty();
    emit kindChanged();
}

void Backend::setTitle(const QString &value)
{
    if (m_project.title == value) return;
    m_project.title = value;
    markDirty();
    emit titleChanged();
    emit projectNameChanged();
}

void Backend::setArtist(const QString &value)
{
    if (m_project.artist == value) return;
    m_project.artist = value;
    markDirty();
    emit artistChanged();
}

void Backend::setYear(int value)
{
    if (m_project.year == value) return;
    m_project.year = value;
    markDirty();
    emit yearChanged();
}

void Backend::setGenre(const QString &value)
{
    if (m_project.genre == value) return;
    m_project.genre = value;
    markDirty();
    emit genreChanged();
}

void Backend::setDescription(const QString &value)
{
    if (m_project.description == value) return;
    m_project.description = value;
    markDirty();
    emit descriptionChanged();
}

void Backend::setRomName(const QString &value)
{
    if (romName() == value) return;
    m_project.build[QStringLiteral("romName")] = value;
    markDirty();
    emit romNameChanged();
}

void Backend::setResolution(const QString &value)
{
    if (value != QStringLiteral("320x240") && value != QStringLiteral("640x480")) return;
    if (resolution() == value) return;
    m_project.build[QStringLiteral("resolution")] = value;
    markDirty();
    emit resolutionChanged();
}

void Backend::applyThemeColor(const char *key, const QString &value)
{
    if (!validColor(value)) return;
    QJsonObject theme = m_project.theme;
    theme[QString::fromLatin1(key)] = value;
    if (theme == m_project.theme) return;
    m_project.theme = std::move(theme);
    markDirty();
    emit themeChanged();
}

void Backend::setThemeBg(const QString &value)
{
    applyThemeColor("bg", value);
}

void Backend::setThemeFg(const QString &value)
{
    applyThemeColor("fg", value);
}

void Backend::setThemeAccent(const QString &value)
{
    applyThemeColor("accent", value);
}

void Backend::setCurrentTrack(int index)
{
    if (index < -1 || index >= m_project.tracks.size()) return;
    if (m_currentTrack == index) return;
    m_currentTrack = index;
    emit currentTrackChanged();
    emit trackVisualizerChanged();
}

void Backend::setTrackTitle(const QString &value)
{
    Track *t = current();
    if (!t || t->title == value) return;
    t->title = value;
    m_model->notify(m_currentTrack);
    markDirty();
}

void Backend::setTrackLyrics(const QString &value)
{
    Track *t = current();
    if (!t || t->lyricsText == value) return;
    t->lyricsText = value;
    markDirty();
}

void Backend::setTrackPreset(const QString &value)
{
    if (value != QStringLiteral("bars") && value != QStringLiteral("wave") &&
        value != QStringLiteral("rings") && value != QStringLiteral("plugin"))
        return;
    Track *t = current();
    if (!t) return;
    QJsonObject vis = t->raw.value(QStringLiteral("visualizer")).toObject();
    if (vis.value(QStringLiteral("preset")).toString() == value) return;
    vis[QStringLiteral("preset")] = value;
    t->raw[QStringLiteral("visualizer")] = vis;
    markDirty();
    emit trackVisualizerChanged();
}

static void setTrackPaletteColor(Track *t, int index, const QString &value)
{
    QJsonObject vis = t->raw.value(QStringLiteral("visualizer")).toObject();
    QJsonArray palette = vis.value(QStringLiteral("palette")).toArray();
    while (palette.size() < 2)
        palette.append(palette.size() == 0 ? QStringLiteral("#ff3b30") : QStringLiteral("#0a84ff"));
    if (palette.at(index).toString() == value) return;
    palette[index] = value;
    vis[QStringLiteral("palette")] = palette;
    t->raw[QStringLiteral("visualizer")] = vis;
}

void Backend::setTrackColor1(const QString &value)
{
    if (!validColor(value)) return;
    Track *t = current();
    if (!t) return;
    setTrackPaletteColor(t, 0, value);
    markDirty();
    emit trackVisualizerChanged();
}

void Backend::setTrackColor2(const QString &value)
{
    if (!validColor(value)) return;
    Track *t = current();
    if (!t) return;
    setTrackPaletteColor(t, 1, value);
    markDirty();
    emit trackVisualizerChanged();
}

void Backend::setTrackPlugin(const QString &value)
{
    Track *t = current();
    if (!t) return;
    QJsonObject vis = t->raw.value(QStringLiteral("visualizer")).toObject();
    if (vis.value(QStringLiteral("plugin")).toString() == value) return;
    if (value.isEmpty()) vis.remove(QStringLiteral("plugin"));
    else vis[QStringLiteral("plugin")] = value;
    t->raw[QStringLiteral("visualizer")] = vis;
    markDirty();
    emit trackVisualizerChanged();
}

void Backend::setSourceRoot(const QString &value)
{
    if (m_sourceRoot == value) return;
    m_sourceRoot = value;
    QSettings().setValue(QStringLiteral("repoRoot"), value);
    emit sourceRootChanged();
}

void Backend::setDockerImage(const QString &value)
{
    if (m_dockerImage == value) return;
    m_dockerImage = value;
    QSettings().setValue(QStringLiteral("dockerImage"), value);
    emit dockerImageChanged();
}

void Backend::setAresCommand(const QString &value)
{
    if (m_aresCommand == value) return;
    m_aresCommand = value;
    QSettings().setValue(QStringLiteral("aresCommand"), value);
    emit aresCommandChanged();
}

void Backend::setSourceRootUrl(const QUrl &dir)
{
    const QString path = dir.toLocalFile();
    if (!path.isEmpty()) setSourceRoot(path);
}

void Backend::refreshDurations()
{
    for (Track &t : m_project.tracks)
        t.duration = t.audio.isEmpty() ? QStringLiteral("—") : wavDuration(m_project.absPath(t.audio));
}

void Backend::reloadAll(bool keepDirty)
{
    refreshDurations();
    m_model->reload();
    if (!keepDirty) {
        const bool wasDirty = m_dirty;
        m_dirty = false;
        if (wasDirty) emit dirtyChanged();
    }
    emit projectChanged();
    emit projectNameChanged();
    emit creditsChanged();
    emit notesChanged();
    emit extrasChanged();
    emit themeChanged();
    emit coverChanged();
    emit romNameChanged();
    emit resolutionChanged();
    emit tracksChanged();
    emit currentTrackChanged();
    emit currentTrackDataChanged();
    emit trackVisualizerChanged();
    emit lastRomChanged();
}

bool Backend::loadProjectPath(const QString &path)
{
    Project p;
    QString error;
    if (!p.load(path, &error)) {
        fail(error);
        return false;
    }
    m_project = std::move(p);
    m_currentTrack = m_project.tracks.isEmpty() ? -1 : 0;
    m_dirty = false;
    m_bundlePath.clear();
    m_lastRom = QDir(m_project.dir).filePath("dist/" + m_project.romName() + ".z64");
    if (!QFileInfo::exists(m_lastRom)) m_lastRom.clear();
    QSettings().setValue(QStringLiteral("lastProject"), path);
    QSettings().remove(QStringLiteral("lastBundle"));
    reloadAll();
    setStatus(QStringLiteral("Opened %1").arg(QDir::toNativeSeparators(m_project.dir)));
    return true;
}

bool Backend::openProject(const QUrl &dir)
{
    const QString path = dir.toLocalFile();
    if (path.isEmpty()) {
        fail(QStringLiteral("Select a local folder."));
        return false;
    }
    return loadProjectPath(path);
}

bool Backend::createProject(const QUrl &dir)
{
    const QString dirPath = dir.toLocalFile();
    if (dirPath.isEmpty()) {
        fail(QStringLiteral("Select a local folder."));
        return false;
    }
    const QFileInfo fi(dirPath);
    if (!fi.isDir()) {
        fail(QStringLiteral("Not a folder: %1").arg(dirPath));
        return false;
    }
    if (QFileInfo::exists(QDir(dirPath).filePath("release.json"))) {
        fail(QStringLiteral("That folder already contains release.json."));
        return false;
    }

    Project p;
    p.dir = QDir(dirPath).absolutePath();
    p.title = QFileInfo(p.dir).fileName();
    p.year = QDate::currentDate().year();
    p.kind = QStringLiteral("single");
    p.theme = QJsonObject{{"bg", "#101014"}, {"fg", "#f2f2f2"}, {"accent", "#ff3b30"}};
    p.build = QJsonObject{
        {"resolution", "320x240"}, {"region", "ntsc"}, {"romName", Project::sanitizeName(p.title)}};
    QDir().mkpath(QDir(p.dir).filePath("audio"));
    QDir().mkpath(QDir(p.dir).filePath("art"));

    QString error;
    if (!p.save(&error)) {
        fail(error);
        return false;
    }

    QSettings().setValue(QStringLiteral("lastProject"), p.dir);
    QSettings().remove(QStringLiteral("lastBundle"));
    m_project = std::move(p);
    m_currentTrack = -1;
    m_dirty = false;
    m_bundlePath.clear();
    m_lastRom.clear();
    reloadAll();
    setStatus(QStringLiteral("New project created"));
    return true;
}

bool Backend::save()
{
    if (!hasProject()) {
        fail(QStringLiteral("Create or open a project first."));
        return false;
    }
    QString error;
    if (!m_project.save(&error)) {
        fail(error);
        return false;
    }
    writeAudioTags();
    if (!m_bundlePath.isEmpty() && !writeBundle(m_bundlePath)) return false;
    if (m_dirty) {
        m_dirty = false;
        emit dirtyChanged();
    }
    emit romNameChanged();
    setStatus(QStringLiteral("Saved"));
    return true;
}

void Backend::writeAudioTags()
{
    for (int i = 0; i < m_project.tracks.size(); ++i) {
        const Track &t = m_project.tracks[i];
        const QString src = m_project.absPath(t.audio);
        if (src.isEmpty() || !QFileInfo::exists(src)) continue;

        const QFileInfo fi(src);
        const QString tmp = fi.dir().filePath(QStringLiteral(".rpm64tag-%1").arg(fi.fileName()));
        QStringList args{
            QStringLiteral("-y"),
            QStringLiteral("-loglevel"),
            QStringLiteral("error"),
            QStringLiteral("-i"),
            src,
            QStringLiteral("-c"),
            QStringLiteral("copy"),
            QStringLiteral("-metadata"),
            QStringLiteral("title=") + t.title,
            QStringLiteral("-metadata"),
            QStringLiteral("artist=") + m_project.artist,
            QStringLiteral("-metadata"),
            QStringLiteral("album=") + m_project.title,
            QStringLiteral("-metadata"),
            QStringLiteral("track=") + QString::number(i + 1),
            QStringLiteral("-metadata"),
            QStringLiteral("date=") + QString::number(m_project.year),
            QStringLiteral("-metadata"),
            QStringLiteral("genre=") + m_project.genre,
        };
        // WAV keeps metadata in a RIFF INFO chunk unless the muxer is told to write ID3.
        if (fi.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) == 0)
            args << QStringLiteral("-write_id3v2") << QStringLiteral("1");
        args << tmp;

        QProcess ff;
        ff.start(QStringLiteral("ffmpeg"), args);
        const bool ok = ff.waitForFinished(60000) && ff.exitStatus() == QProcess::NormalExit &&
                        ff.exitCode() == 0 && QFileInfo(tmp).size() > 0;
        const QByteArray tmpName = QFile::encodeName(tmp);
        const QByteArray srcName = QFile::encodeName(src);
        // std::rename replaces the destination atomically, so a failed tag write cannot lose audio.
        if (!ok || std::rename(tmpName.constData(), srcName.constData()) != 0) QFile::remove(tmp);
    }
}

QString Backend::addGenre(const QString &name)
{
    QString tag = m_genreDb.add(name);
    if (tag.isEmpty()) return QString();
    emit genresChanged();
    return tag;
}

bool Backend::saveBundle(const QUrl &file)
{
    if (!hasProject()) {
        fail(QStringLiteral("Create or open a project first."));
        return false;
    }

    QString path = file.toLocalFile();
    if (path.isEmpty()) {
        fail(QStringLiteral("Select a bundle file."));
        return false;
    }
    if (!path.endsWith(QStringLiteral(".rpm64"), Qt::CaseInsensitive)) path += QStringLiteral(".rpm64");

    const QString previous = m_bundlePath;
    m_bundlePath = path;
    if (!save()) {
        m_bundlePath = previous;
        return false;
    }
    QSettings().setValue(QStringLiteral("lastBundle"), path);
    setStatus(QStringLiteral("Bundle saved: %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool Backend::writeBundle(const QString &path)
{
    QFile::remove(path);
    QStringList args{QStringLiteral("-r"),
                     QStringLiteral("-X"),
                     QStringLiteral("-q"),
                     path,
                     QStringLiteral("release.json")};
    for (const char *name : {"audio", "art", "lyrics", "notes", "extras"}) {
        const QString dir = QString::fromLatin1(name);
        if (QDir(m_project.dir).exists(dir)) args << dir;
    }

    QProcess zip;
    zip.setWorkingDirectory(m_project.dir);
    zip.start(QStringLiteral("zip"), args);
    if (!zip.waitForFinished(120000) || zip.exitStatus() != QProcess::NormalExit || zip.exitCode() != 0) {
        const QString detail = zip.error() == QProcess::FailedToStart
                                   ? QStringLiteral("zip not found on PATH")
                                   : QString::fromLocal8Bit(zip.readAllStandardError()).trimmed();
        fail(QStringLiteral("Could not write bundle: %1").arg(detail));
        return false;
    }
    return true;
}

bool Backend::openBundle(const QUrl &file)
{
    const QString path = file.toLocalFile();
    if (path.isEmpty() || !QFileInfo(path).isFile()) {
        fail(QStringLiteral("Select a bundle file."));
        return false;
    }

    const QByteArray digest =
        QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex().left(8);
    const QString work = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
                         QStringLiteral("/bundles/") + QFileInfo(path).completeBaseName() + QLatin1Char('-') +
                         QString::fromLatin1(digest);
    QDir(work).removeRecursively();
    QDir().mkpath(work);

    QProcess unzip;
    unzip.start(QStringLiteral("unzip"),
                {QStringLiteral("-q"), QStringLiteral("-o"), path, QStringLiteral("-d"), work});
    if (!unzip.waitForFinished(120000) || unzip.exitStatus() != QProcess::NormalExit ||
        unzip.exitCode() != 0) {
        const QString detail = unzip.error() == QProcess::FailedToStart
                                   ? QStringLiteral("unzip not found on PATH")
                                   : QString::fromLocal8Bit(unzip.readAllStandardError()).trimmed();
        fail(QStringLiteral("Could not open bundle: %1").arg(detail));
        return false;
    }
    if (!QFileInfo::exists(QDir(work).filePath(QStringLiteral("release.json")))) {
        fail(QStringLiteral("Bundle has no release.json."));
        return false;
    }
    if (!loadProjectPath(work)) return false;
    m_bundlePath = path;
    QSettings().setValue(QStringLiteral("lastBundle"), path);
    setStatus(QStringLiteral("Opened bundle: %1").arg(QFileInfo(path).fileName()));
    return true;
}

void Backend::discardChanges()
{
    if (!m_dirty) return;
    m_dirty = false;
    emit dirtyChanged();
}

QString Backend::importFile(const QString &src, const QString &subdir, const QString &base)
{
    const QFileInfo fi(src);
    const QString ext = fi.suffix();
    QString name = Project::sanitizeName(base);
    if (name.isEmpty()) name = QStringLiteral("file");
    QDir d(m_project.dir);
    d.mkpath(subdir);
    QString rel = subdir + QLatin1Char('/') + name + (ext.isEmpty() ? QString() : QLatin1Char('.') + ext);
    int n = 2;
    while (QFileInfo::exists(d.filePath(rel))) {
        rel = subdir + QLatin1Char('/') + name + QStringLiteral("-%1").arg(n++) +
              (ext.isEmpty() ? QString() : QLatin1Char('.') + ext);
    }
    if (!QFile::copy(src, d.filePath(rel))) return QString();
    return rel;
}

QString Backend::importAudioFile(const QString &src)
{
    const QFileInfo fi(src);
    const QString base = fi.completeBaseName();
    if (fi.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) == 0) {
        // pack.py only analyzes 8/16-bit PCM WAV, so anything else is decoded.
        int bits = 0;
        if (wavInfo(src, nullptr, nullptr, nullptr, &bits) && (bits == 8 || bits == 16))
            return importFile(src, QStringLiteral("audio"), base);
    }

    QTemporaryFile tmp(QDir::tempPath() + QStringLiteral("/rpm64-XXXXXX.wav"));
    if (!tmp.open()) return QString();
    const QString tmpPath = tmp.fileName();
    tmp.close();

    QProcess ff;
    ff.start(QStringLiteral("ffmpeg"),
             {QStringLiteral("-y"),
              QStringLiteral("-loglevel"),
              QStringLiteral("error"),
              QStringLiteral("-i"),
              src,
              QStringLiteral("-ar"),
              QStringLiteral("48000"),
              QStringLiteral("-ac"),
              QStringLiteral("2"),
              QStringLiteral("-c:a"),
              QStringLiteral("pcm_s16le"),
              tmpPath});
    const bool ok = ff.waitForStarted(3000) && ff.waitForFinished(180000) &&
                    ff.exitStatus() == QProcess::NormalExit && ff.exitCode() == 0;
    if (!ok) {
        fail(QStringLiteral("FFmpeg could not decode %1. Install ffmpeg, or use a "
                            "16-bit PCM WAV.\n%2")
                 .arg(fi.fileName(), QString::fromLocal8Bit(ff.readAllStandardError())));
        QFile::remove(tmpPath);
        return QString();
    }
    const QString rel = importFile(tmpPath, QStringLiteral("audio"), base);
    QFile::remove(tmpPath);
    return rel;
}

void Backend::importCover(const QUrl &file)
{
    if (!hasProject()) return;
    const QString rel = importFile(file.toLocalFile(), QStringLiteral("art"), QStringLiteral("cover"));
    if (rel.isEmpty()) {
        fail(QStringLiteral("Could not copy the cover image."));
        return;
    }
    m_project.cover = rel;
    markDirty();
    emit coverChanged();
    setStatus(QStringLiteral("Cover updated"));
}

void Backend::importAudio(const QUrl &file)
{
    Track *t = current();
    if (!t) return;
    const QString rel = importAudioFile(file.toLocalFile());
    if (rel.isEmpty()) return;
    t->audio = rel;
    t->duration = wavDuration(m_project.absPath(rel));
    const AudioTags tags = readAudioTags(file.toLocalFile());
    if ((t->title.isEmpty() || t->title == QStringLiteral("Untitled track")) && !tags.title.isEmpty())
        t->title = tags.title;
    if (m_project.artist.isEmpty() && !tags.artist.isEmpty()) m_project.artist = tags.artist;
    m_model->notify(m_currentTrack);
    markDirty();
    emit currentTrackDataChanged();
    emit titleChanged();
    emit artistChanged();
    setStatus(QStringLiteral("Audio updated"));
}

static AudioTags readAudioTags(const QString &path)
{
    static const bool haveProbe = !QStandardPaths::findExecutable(QStringLiteral("ffprobe")).isEmpty();
    AudioTags out;
    if (!haveProbe) return out;
    QProcess probe;
    probe.start(QStringLiteral("ffprobe"),
                {QStringLiteral("-v"),
                 QStringLiteral("error"),
                 QStringLiteral("-print_format"),
                 QStringLiteral("json"),
                 QStringLiteral("-show_format"),
                 path});
    if (!probe.waitForStarted(1500) || !probe.waitForFinished(3000)) return out;
    const QJsonObject root = QJsonDocument::fromJson(probe.readAllStandardOutput()).object();
    const QJsonObject tags =
        root.value(QStringLiteral("format")).toObject().value(QStringLiteral("tags")).toObject();
    QHash<QString, QString> map;
    for (auto it = tags.begin(); it != tags.end(); ++it)
        map.insert(it.key().toLower(), it.value().toString());
    out.title = map.value(QStringLiteral("title"));
    out.artist = map.value(QStringLiteral("artist"));
    out.album = map.value(QStringLiteral("album"));
    out.genre = map.value(QStringLiteral("genre"));
    out.date = map.value(QStringLiteral("date"), map.value(QStringLiteral("year")));
    QString track = map.value(QStringLiteral("track"));
    if (track.contains(QLatin1Char('/'))) track = track.section(QLatin1Char('/'), 0, 0);
    out.track = track.toInt();
    return out;
}

int Backend::importPaths(const QVariantList &files)
{
    struct Item {
        QString path;
        AudioTags tags;
    };
    QList<Item> items;
    for (const QVariant &v : files) {
        const QString path = localPathFromVariant(v);
        if (path.isEmpty()) continue;
        const QFileInfo fi(path);
        if (fi.isDir()) {
            QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString f = it.next();
                if (isAudioFile(f)) items.append({f, readAudioTags(f)});
            }
        } else if (fi.isFile() && isAudioFile(path)) {
            items.append({path, readAudioTags(path)});
        }
    }
    if (items.isEmpty()) {
        fail(QStringLiteral("No supported audio files found. Supported: %1")
                 .arg(audioExtensions().join(QStringLiteral(", "))));
        return 0;
    }
    std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
        const int at = a.tags.track > 0 ? a.tags.track : 9999;
        const int bt = b.tags.track > 0 ? b.tags.track : 9999;
        if (at != bt) return at < bt;
        return QFileInfo(a.path).fileName().localeAwareCompare(QFileInfo(b.path).fileName()) < 0;
    });

    int added = 0;
    QString firstArtist, firstGenre, firstAlbum, firstDate;
    for (const Item &item : items) {
        const QString rel = importAudioFile(item.path);
        if (rel.isEmpty()) continue;
        Track t;
        t.title = item.tags.title.isEmpty() ? QFileInfo(item.path).completeBaseName() : item.tags.title;
        t.audio = rel;
        t.duration = wavDuration(m_project.absPath(rel));
        m_project.tracks.append(t);
        if (firstArtist.isEmpty()) firstArtist = item.tags.artist;
        if (firstGenre.isEmpty()) firstGenre = item.tags.genre;
        if (firstAlbum.isEmpty()) firstAlbum = item.tags.album;
        if (firstDate.isEmpty()) firstDate = item.tags.date;
        ++added;
    }
    if (!added) return 0;

    if (m_project.artist.isEmpty() && !firstArtist.isEmpty()) {
        m_project.artist = std::move(firstArtist);
        emit artistChanged();
    }
    if (m_project.genre.isEmpty() && !firstGenre.isEmpty()) {
        m_project.genre = std::move(firstGenre);
        emit genreChanged();
    }
    const QString folderName = QFileInfo(m_project.dir).fileName();
    if (!firstAlbum.isEmpty() && (m_project.title.isEmpty() || m_project.title == folderName)) {
        m_project.title = std::move(firstAlbum);
        emit titleChanged();
        emit projectNameChanged();
    }
    const QDate now = QDate::currentDate();
    if (!firstDate.isEmpty() && m_project.year == now.year()) {
        bool ok = false;
        const int year = firstDate.left(4).toInt(&ok);
        if (ok && year >= 1900 && year <= 2100) {
            m_project.year = year;
            emit yearChanged();
        }
    }
    m_currentTrack = static_cast<int>(m_project.tracks.size()) - 1;
    m_model->reload();
    markDirty();
    emit tracksChanged();
    emit currentTrackChanged();
    emit currentTrackDataChanged();
    setStatus(QStringLiteral("Added %1 track(s)").arg(added));
    return added;
}

int Backend::importTracks(const QVariantList &files)
{
    return importPaths(files);
}

int Backend::importTracksFolder(const QUrl &folder)
{
    const QString path = folder.toLocalFile();
    if (path.isEmpty()) return 0;
    return importPaths(QVariantList{QUrl::fromLocalFile(path)});
}

void Backend::importArtwork(const QUrl &file)
{
    Track *t = current();
    if (!t) return;
    const QString rel = importFile(
        file.toLocalFile(),
        QStringLiteral("art"),
        QStringLiteral("track%1art").arg(m_currentTrack + 1, 2, 10, QLatin1Char('0')));
    if (rel.isEmpty()) {
        fail(QStringLiteral("Could not copy the artwork."));
        return;
    }
    t->artwork = rel;
    m_model->notify(m_currentTrack);
    markDirty();
    emit currentTrackDataChanged();
    setStatus(QStringLiteral("Artwork updated"));
}

void Backend::previewCurrent()
{
    const Track *t = current();
    if (!t || t->audio.isEmpty()) return;
    const QString path = m_project.absPath(t->audio);
    if (!QFileInfo::exists(path)) {
        fail(QStringLiteral("Audio file is missing."));
        return;
    }
    if (!QProcess::startDetached(QStringLiteral("ffplay"),
                                 {QStringLiteral("-autoexit"), QStringLiteral("-nodisp"), path}))
        fail(QStringLiteral("Could not start ffplay. Install ffmpeg."));
}

void Backend::addCredit()
{
    m_project.credits.append({QString(), QString()});
    markDirty();
    emit creditsChanged();
}

void Backend::removeCredit(int index)
{
    if (index < 0 || index >= m_project.credits.size()) return;
    m_project.credits.removeAt(index);
    markDirty();
    emit creditsChanged();
}

void Backend::setCredit(int index, const QString &role, const QString &name)
{
    if (index < 0 || index >= m_project.credits.size()) return;
    if (m_project.credits[index].role == role && m_project.credits[index].name == name) return;
    m_project.credits[index].role = role;
    m_project.credits[index].name = name;
    markDirty();
}

void Backend::addNote()
{
    Note n;
    n.title = QStringLiteral("Page %1").arg(m_project.notes.size() + 1);
    m_project.notes.append(n);
    markDirty();
    emit notesChanged();
    setStatus(QStringLiteral("Liner note added"));
}

void Backend::removeNote(int index)
{
    if (index < 0 || index >= m_project.notes.size()) return;
    m_project.notes.removeAt(index);
    markDirty();
    emit notesChanged();
}

void Backend::moveNote(int from, int to)
{
    if (from < 0 || from >= m_project.notes.size() || to < 0 || to >= m_project.notes.size() || from == to)
        return;
    m_project.notes.swapItemsAt(from, to);
    markDirty();
    emit notesChanged();
}

void Backend::setNoteField(int index, const QString &field, const QString &value)
{
    if (index < 0 || index >= m_project.notes.size()) return;
    Note &n = m_project.notes[index];
    if (field == QStringLiteral("title")) {
        if (n.title == value) return;
        n.title = value;
    } else if (field == QStringLiteral("text")) {
        if (n.text == value) return;
        n.text = value;
    } else {
        return;
    }
    markDirty();
}

void Backend::importNoteImage(int index, const QUrl &file)
{
    if (index < 0 || index >= m_project.notes.size()) return;
    const QString rel = importFile(file.toLocalFile(),
                                   QStringLiteral("notes"),
                                   QStringLiteral("note%1").arg(index + 1, 2, 10, QLatin1Char('0')));
    if (rel.isEmpty()) {
        fail(QStringLiteral("Could not copy the note image."));
        return;
    }
    m_project.notes[index].image = rel;
    markDirty();
    emit notesChanged();
    setStatus(QStringLiteral("Liner note artwork updated"));
}

void Backend::addExtra()
{
    Extra e;
    QString id;
    int n = static_cast<int>(m_project.extras.size()) + 1;
    do {
        id = QStringLiteral("plugin%1").arg(n++);
    } while (std::any_of(
        m_project.extras.begin(), m_project.extras.end(), [&](const Extra &x) { return x.id == id; }));
    e.id = std::move(id);
    e.title = QStringLiteral("New Extra");
    e.type = QStringLiteral("app");
    m_project.extras.append(e);
    markDirty();
    emit extrasChanged();
    setStatus(QStringLiteral("Extra added"));
}

void Backend::removeExtra(int index)
{
    if (index < 0 || index >= m_project.extras.size()) return;
    m_project.extras.removeAt(index);
    markDirty();
    emit extrasChanged();
}

void Backend::moveExtra(int from, int to)
{
    if (from < 0 || from >= m_project.extras.size() || to < 0 || to >= m_project.extras.size() || from == to)
        return;
    m_project.extras.swapItemsAt(from, to);
    markDirty();
    emit extrasChanged();
}

void Backend::setExtraField(int index, const QString &field, const QString &value)
{
    if (index < 0 || index >= m_project.extras.size()) return;
    Extra &e = m_project.extras[index];
    if (field == QStringLiteral("title")) {
        if (e.title == value) return;
        e.title = value;
    } else if (field == QStringLiteral("id")) {
        const QString id = Project::sanitizeName(value);
        if (e.id == id) return;
        e.id = id;
    } else if (field == QStringLiteral("source")) {
        if (e.source == value) return;
        e.source = value;
    } else if (field == QStringLiteral("type")) {
        if (value != QStringLiteral("app") && value != QStringLiteral("visual")) return;
        if (e.type == value) return;
        e.type = value;
        markDirty();
        emit extrasChanged();
        return;
    } else {
        return;
    }
    markDirty();
}

void Backend::importExtraSource(int index, const QUrl &file)
{
    if (index < 0 || index >= m_project.extras.size()) return;
    QString id = m_project.extras[index].id;
    if (id.isEmpty()) id = QStringLiteral("plugin%1").arg(index + 1);
    const QString rel = importFile(file.toLocalFile(), QStringLiteral("extras"), id);
    if (rel.isEmpty()) {
        fail(QStringLiteral("Could not copy the plugin source."));
        return;
    }
    m_project.extras[index].source = rel;
    markDirty();
    emit extrasChanged();
    setStatus(QStringLiteral("Plugin source updated"));
}

void Backend::importExtraIcon(int index, const QUrl &file)
{
    if (index < 0 || index >= m_project.extras.size()) return;
    QString id = m_project.extras[index].id;
    if (id.isEmpty()) id = QStringLiteral("plugin%1").arg(index + 1);
    const QString rel = importFile(file.toLocalFile(), QStringLiteral("art"), id + QStringLiteral("_icon"));
    if (rel.isEmpty()) {
        fail(QStringLiteral("Could not copy the plugin icon."));
        return;
    }
    m_project.extras[index].icon = rel;
    markDirty();
    emit extrasChanged();
    setStatus(QStringLiteral("Plugin icon updated"));
}

void Backend::addExtraAssets(int index, const QVariantList &files)
{
    if (index < 0 || index >= m_project.extras.size()) return;
    Extra &e = m_project.extras[index];
    QString id = e.id;
    if (id.isEmpty()) id = QStringLiteral("plugin%1").arg(index + 1);
    int added = 0;
    for (const QVariant &v : files) {
        const QString src = localPathFromVariant(v);
        if (src.isEmpty()) continue;
        const QString rel = importFile(
            src, QStringLiteral("extras/%1_assets").arg(id), QFileInfo(src).completeBaseName());
        if (rel.isEmpty()) continue;
        e.assets.append(rel);
        ++added;
    }
    if (added) {
        markDirty();
        emit extrasChanged();
        setStatus(QStringLiteral("Added %1 plugin asset(s)").arg(added));
    }
}

void Backend::removeExtraAsset(int index, int asset)
{
    if (index < 0 || index >= m_project.extras.size()) return;
    Extra &e = m_project.extras[index];
    if (asset < 0 || asset >= e.assets.size()) return;
    e.assets.removeAt(asset);
    markDirty();
    emit extrasChanged();
}

void Backend::removeTrack(int index)
{
    if (index < 0 || index >= m_project.tracks.size()) return;
    m_project.tracks.removeAt(index);
    m_currentTrack = qMin(index, static_cast<int>(m_project.tracks.size()) - 1);
    m_model->reload();
    markDirty();
    emit tracksChanged();
    emit currentTrackChanged();
    emit currentTrackDataChanged();
}

void Backend::moveTrack(int from, int to)
{
    if (from < 0 || from >= m_project.tracks.size() || to < 0 || to >= m_project.tracks.size() || from == to)
        return;
    m_project.tracks.swapItemsAt(from, to);
    m_currentTrack = to;
    m_model->reload();
    markDirty();
    emit tracksChanged();
    emit currentTrackChanged();
    emit currentTrackDataChanged();
}

bool Backend::build()
{
    if (m_busy) return false;
    if (!save()) return false;

    if (m_project.title.trimmed().isEmpty()) {
        fail(QStringLiteral("Release title is empty."));
        return false;
    }
    if (m_project.tracks.isEmpty()) {
        fail(QStringLiteral("Add at least one track."));
        return false;
    }
    for (int i = 0; i < m_project.tracks.size(); ++i) {
        const Track &t = m_project.tracks[i];
        if (t.audio.isEmpty()) {
            fail(QStringLiteral("Track %1 has no audio file.").arg(i + 1));
            return false;
        }
        if (!QFileInfo::exists(m_project.absPath(t.audio))) {
            fail(QStringLiteral("Track %1 audio is missing: %2").arg(i + 1).arg(t.audio));
            return false;
        }
    }
    for (int i = 0; i < m_project.extras.size(); ++i) {
        const Extra &e = m_project.extras[i];
        if (e.type != QStringLiteral("app") && e.type != QStringLiteral("visual")) {
            fail(QStringLiteral("Extra %1: type must be app or visual.").arg(i + 1));
            return false;
        }
        if (e.source.isEmpty() || !QFileInfo::exists(m_project.absPath(e.source))) {
            fail(QStringLiteral("Extra %1 has no source file.").arg(i + 1));
            return false;
        }
        if (!e.icon.isEmpty() && !QFileInfo::exists(m_project.absPath(e.icon))) {
            fail(QStringLiteral("Extra %1 icon is missing.").arg(i + 1));
            return false;
        }
        for (const QString &a : e.assets) {
            if (!QFileInfo::exists(m_project.absPath(a))) {
                fail(QStringLiteral("Extra %1 asset is missing: %2").arg(i + 1).arg(a));
                return false;
            }
        }
    }
    if (!QFileInfo::exists(QDir(m_sourceRoot).filePath("runtime/Makefile"))) {
        fail(QStringLiteral("Set the 64RPM source root on the Build page."));
        return false;
    }
    if (m_dockerImage.isEmpty()) {
        fail(QStringLiteral("Set the builder Docker image on the Build page."));
        return false;
    }

    const QString projectAbs = QDir(m_project.dir).absolutePath();
    QStringList args{QStringLiteral("run"), QStringLiteral("--rm")};
#ifdef Q_OS_UNIX
    args << QStringLiteral("--user") << QStringLiteral("%1:%2").arg(getuid()).arg(getgid());
#endif
    args << QStringLiteral("-v") << m_sourceRoot + QStringLiteral(":/work") << QStringLiteral("-v")
         << projectAbs + QStringLiteral(":/project") << QStringLiteral("-w")
         << QStringLiteral("/work/runtime") << m_dockerImage << QStringLiteral("make")
         << QStringLiteral("PROJECT=/project");

    m_log.clear();
    appendLog(QStringLiteral("$ docker %1\n").arg(args.join(QLatin1Char(' '))));
    m_busy = true;
    m_buildSignaled = false;
    emit busyChanged();
    setStatus(QStringLiteral("Building…"));
    m_build->setWorkingDirectory(m_sourceRoot);
    m_build->start(QStringLiteral("docker"), args);
    if (!m_build->waitForStarted(3000)) {
        appendLog(QStringLiteral("Failed to start docker: %1\n").arg(m_build->errorString()));
        finishBuild(false);
        return false;
    }
    return true;
}

bool Backend::buildImage()
{
    if (m_busy) return false;
    const QString repo = m_sourceRoot.trimmed();
    if (!QFileInfo::exists(QDir(repo).filePath("docker/Dockerfile"))) {
        fail(QStringLiteral("Builder Dockerfile not found under the source root."));
        return false;
    }
    if (m_dockerImage.isEmpty()) {
        fail(QStringLiteral("Set the builder Docker image name."));
        return false;
    }
    QStringList args{
        QStringLiteral("build"), QStringLiteral("-t"), m_dockerImage, QDir(repo).filePath("docker")};
    m_log.clear();
    appendLog(QStringLiteral("$ docker %1\n").arg(args.join(QLatin1Char(' '))));
    m_busy = true;
    m_imageBuild = true;
    m_buildSignaled = false;
    emit busyChanged();
    setStatus(QStringLiteral("Building builder image…"));
    m_build->setWorkingDirectory(repo);
    m_build->start(QStringLiteral("docker"), args);
    if (!m_build->waitForStarted(3000)) {
        appendLog(QStringLiteral("Failed to start docker: %1\n").arg(m_build->errorString()));
        finishImageBuild(false);
        return false;
    }
    return true;
}

void Backend::finishImageBuild(bool success)
{
    if (m_buildSignaled) return;
    m_buildSignaled = true;
    m_imageBuild = false;
    m_busy = false;
    emit busyChanged();
    setStatus(success ? QStringLiteral("Builder image ready") : QStringLiteral("Builder image build failed"));
    if (m_batch) {
        const QByteArray out = m_log.toLocal8Bit();
        std::fwrite(out.constData(), 1, size_t(out.size()), stderr);
    }
    emit imageBuildFinished(success);
}

void Backend::finishBuild(bool success)
{
    if (m_buildSignaled) return;
    m_buildSignaled = true;
    if (success) copyRom();
    else setStatus(QStringLiteral("Build failed"));
    m_busy = false;
    emit busyChanged();
    if (m_batch) {
        const QByteArray out = m_log.toLocal8Bit();
        std::fwrite(out.constData(), 1, size_t(out.size()), stderr);
    }
    emit buildFinished(success);
}

void Backend::copyRom()
{
    const QString src = QDir(m_sourceRoot).filePath("runtime/rpm64.z64");
    if (!QFileInfo::exists(src)) {
        appendLog(QStringLiteral("Build reported success but %1 is missing.\n").arg(src));
        setStatus(QStringLiteral("ROM missing after build"));
        return;
    }
    const QString dist = QDir(m_project.dir).filePath("dist");
    QDir().mkpath(dist);
    const QString dst = QDir(dist).filePath(m_project.romName() + QStringLiteral(".z64"));
    QFile::remove(dst);
    if (!QFile::copy(src, dst)) {
        appendLog(QStringLiteral("Could not copy ROM to %1\n").arg(dst));
        setStatus(QStringLiteral("Could not copy ROM"));
        return;
    }
    m_lastRom = dst;
    emit lastRomChanged();
    appendLog(QStringLiteral("ROM written: %1 (%2 KB)\n").arg(dst).arg(QFileInfo(dst).size() / 1024));
    setStatus(QStringLiteral("ROM ready: %1").arg(QFileInfo(dst).fileName()));
}

void Backend::runAres()
{
    if (m_lastRom.isEmpty() || !QFileInfo::exists(m_lastRom))
        m_lastRom = QDir(m_project.dir).filePath("dist/" + m_project.romName() + ".z64");
    if (!QFileInfo::exists(m_lastRom)) {
        fail(QStringLiteral("Build the release first."));
        return;
    }
    QString cmd = m_aresCommand;
    if (!cmd.contains(QStringLiteral("{rom}"))) cmd += QStringLiteral(" \"%1\"").arg(m_lastRom);
    cmd.replace(QStringLiteral("{rom}"), m_lastRom);
    QStringList args = QProcess::splitCommand(cmd);
    if (args.isEmpty()) {
        fail(QStringLiteral("The Ares command is empty."));
        return;
    }
    const QString program = args.takeFirst();
    if (!QProcess::startDetached(program, args, m_project.dir))
        fail(QStringLiteral("Could not start %1").arg(program));
    else setStatus(QStringLiteral("Started Ares"));
}

void Backend::openOutput()
{
    if (m_project.dir.isEmpty()) return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(m_project.dir).filePath("dist")));
}

QVariantMap Backend::storageEstimate() const
{
    constexpr double mbBytes = 1024.0 * 1024.0;
    constexpr double cartLimitMb = 64.0;
    constexpr double comfortableMb = 32.0;
    constexpr double warnMb = 48.0;

    const double baseBytes = 360.0 * 1024.0;
    double audioBytes = 0.0;
    double visBytes = 0.0;
    double imageBytes = 0.0;
    double maxCpu = 0.0;
    int count = 0;

    for (const Track &t : m_project.tracks) {
        double seconds = 0;
        if (!wavInfo(m_project.absPath(t.audio), &seconds, nullptr, nullptr)) continue;
        ++count;
        // The build resamples to 48 kHz and downmixes to mono Opus.
        const double bytesPerSec = 6250.0;
        audioBytes += seconds * bytesPerSec;
        visBytes += seconds * 30.0 * 16.0;
        if (20.0 > maxCpu) maxCpu = 20.0;
    }

    auto addImage = [&](const QString &rel) {
        if (rel.isEmpty()) return;
        const QFileInfo fi(m_project.absPath(rel));
        if (fi.exists()) imageBytes += double(fi.size());
    };
    addImage(m_project.cover);
    for (const Track &t : m_project.tracks)
        addImage(t.artwork);
    for (const Note &n : m_project.notes)
        addImage(n.image);

    const double total = baseBytes + audioBytes + visBytes + imageBytes;
    const double mb = total / mbBytes;

    return {
        {QStringLiteral("usedMb"), mb},
        {QStringLiteral("limitMb"), cartLimitMb},
        {QStringLiteral("targetMb"), comfortableMb},
        {QStringLiteral("freeMb"), std::max(0.0, cartLimitMb - mb)},
        {QStringLiteral("percent"), std::max(0.0, 100.0 * mb / cartLimitMb)},
        {QStringLiteral("overLimit"), mb > cartLimitMb},
        {QStringLiteral("warn"), mb >= warnMb && mb <= cartLimitMb},
        {QStringLiteral("audioMb"), audioBytes / mbBytes},
        {QStringLiteral("visMb"), visBytes / mbBytes},
        {QStringLiteral("imageMb"), imageBytes / mbBytes},
        {QStringLiteral("baseMb"), baseBytes / mbBytes},
        {QStringLiteral("trackCount"), count},
        {QStringLiteral("cpuPercent"), maxCpu},
    };
}

QString Backend::estimate() const
{
    const QVariantMap s = storageEstimate();
    const double mb = s.value(QStringLiteral("usedMb")).toDouble();
    const double cpu = s.value(QStringLiteral("cpuPercent")).toDouble();
    const int count = s.value(QStringLiteral("trackCount")).toInt();
    const bool over = s.value(QStringLiteral("overLimit")).toBool();

    QString text =
        QStringLiteral("%1 MB estimated ROM · %2% Opus CPU").arg(mb, 0, 'f', 1).arg(cpu, 0, 'f', 0);
    if (count == 0) text += QStringLiteral(" · add audio for a real estimate");
    if (over) text += QStringLiteral(" · over the 64 MB cart limit");
    return text;
}

void Backend::loadSettings()
{
    QSettings s;
    const QString savedRoot = s.value(QStringLiteral("repoRoot")).toString();
    if (!savedRoot.isEmpty() && QFileInfo::exists(savedRoot + QStringLiteral("/runtime/Makefile")))
        m_sourceRoot = savedRoot;
    else m_sourceRoot = Project::discoverRepoRoot();
    if (m_sourceRoot.isEmpty()) m_sourceRoot = Project::discoverRepoRoot();
    m_dockerImage = s.value(QStringLiteral("dockerImage"), QStringLiteral("rpm64-builder")).toString();
    m_aresCommand = s.value(QStringLiteral("aresCommand"), QString::fromLatin1(kAresDefault)).toString();
    m_darkMode = s.value(QStringLiteral("darkMode"), false).toBool();
}

void Backend::appendLog(const QString &text)
{
    if (text.isEmpty()) return;
    m_log += text;
    emit logChanged();
}

bool Backend::wavInfo(const QString &path, double *seconds, int *rate, int *channels, int *bits)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QDataStream in(&f);
    in.setByteOrder(QDataStream::LittleEndian);

    char riff[4], wave[4];
    quint32 riffSize = 0;
    if (in.readRawData(riff, 4) != 4 || memcmp(riff, "RIFF", 4) != 0) return false;
    in >> riffSize;
    if (in.readRawData(wave, 4) != 4 || memcmp(wave, "WAVE", 4) != 0) return false;

    quint32 byteRate = 0, dataSize = 0;
    quint16 channelCount = 0, sampleBits = 0;
    quint32 sampleRate = 0;
    while (!in.atEnd()) {
        char id[4];
        quint32 size = 0;
        if (in.readRawData(id, 4) != 4) break;
        in >> size;
        if (memcmp(id, "fmt ", 4) == 0) {
            quint16 format = 0, bits = 0, align = 0;
            in >> format >> channelCount >> sampleRate >> byteRate >> align >> bits;
            sampleBits = bits;
            if (size > 16) f.seek(f.pos() + size - 16);
        } else if (memcmp(id, "data", 4) == 0) {
            dataSize = size;
            break;
        } else {
            f.seek(f.pos() + size + (size % 2));
        }
    }
    if (byteRate == 0 || dataSize == 0) return false;
    if (seconds) *seconds = double(dataSize) / double(byteRate);
    if (rate) *rate = int(sampleRate);
    if (channels) *channels = int(channelCount);
    if (bits) *bits = int(sampleBits);
    return true;
}

QString Backend::wavDuration(const QString &path)
{
    double seconds = 0;
    if (!wavInfo(path, &seconds, nullptr, nullptr)) return QStringLiteral("—");
    const int total = static_cast<int>(std::lround(seconds));
    return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}
