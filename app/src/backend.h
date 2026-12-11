// SPDX-License-Identifier: MIT
#pragma once

#include <QAbstractListModel>
#include <QObject>
#include <QProcess>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "genredb.h"
#include "project.h"

class TrackListModel : public QAbstractListModel {
    Q_OBJECT
  public:
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        AudioRole,
        ArtworkRole,
        DurationRole,
        AudioPathRole,
        ArtPathRole,
        LyricsRole,
    };

    explicit TrackListModel(Project *project, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void reload();
    void notify(int row);

  private:
    Project *m_project;
};

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString projectDir READ projectDir NOTIFY projectChanged)
    Q_PROPERTY(QString projectName READ projectName NOTIFY projectNameChanged)
    Q_PROPERTY(bool hasProject READ hasProject NOTIFY projectChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged)
    Q_PROPERTY(QString version READ version CONSTANT)

    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY kindChanged)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString artist READ artist WRITE setArtist NOTIFY artistChanged)
    Q_PROPERTY(int year READ year WRITE setYear NOTIFY yearChanged)
    Q_PROPERTY(QString genre READ genre WRITE setGenre NOTIFY genreChanged)
    Q_PROPERTY(QStringList genres READ genres NOTIFY genresChanged)
    Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged)
    Q_PROPERTY(QString romName READ romName WRITE setRomName NOTIFY romNameChanged)
    Q_PROPERTY(QString resolution READ resolution WRITE setResolution NOTIFY resolutionChanged)
    Q_PROPERTY(QUrl coverUrl READ coverUrl NOTIFY coverChanged)
    Q_PROPERTY(QVariantList credits READ credits NOTIFY creditsChanged)
    Q_PROPERTY(QVariantList notes READ notes NOTIFY notesChanged)
    Q_PROPERTY(QVariantList extras READ extras NOTIFY extrasChanged)
    Q_PROPERTY(QString themeBg READ themeBg WRITE setThemeBg NOTIFY themeChanged)
    Q_PROPERTY(QString themeFg READ themeFg WRITE setThemeFg NOTIFY themeChanged)
    Q_PROPERTY(QString themeAccent READ themeAccent WRITE setThemeAccent NOTIFY themeChanged)

    Q_PROPERTY(TrackListModel *tracksModel READ tracksModel CONSTANT)
    Q_PROPERTY(int trackCount READ trackCount NOTIFY tracksChanged)
    Q_PROPERTY(int currentTrack READ currentTrack WRITE setCurrentTrack NOTIFY currentTrackChanged)
    Q_PROPERTY(QString trackTitle READ trackTitle WRITE setTrackTitle NOTIFY currentTrackDataChanged)
    Q_PROPERTY(QString trackAudio READ trackAudio NOTIFY currentTrackDataChanged)
    Q_PROPERTY(QString trackArtwork READ trackArtwork NOTIFY currentTrackDataChanged)
    Q_PROPERTY(QString trackDuration READ trackDuration NOTIFY currentTrackDataChanged)
    Q_PROPERTY(QString trackLyrics READ trackLyrics WRITE setTrackLyrics)
    Q_PROPERTY(QUrl trackArtUrl READ trackArtUrl NOTIFY currentTrackDataChanged)
    Q_PROPERTY(QString trackPreset READ trackPreset WRITE setTrackPreset NOTIFY trackVisualizerChanged)
    Q_PROPERTY(QString trackColor1 READ trackColor1 WRITE setTrackColor1 NOTIFY trackVisualizerChanged)
    Q_PROPERTY(QString trackColor2 READ trackColor2 WRITE setTrackColor2 NOTIFY trackVisualizerChanged)
    Q_PROPERTY(QString trackPlugin READ trackPlugin WRITE setTrackPlugin NOTIFY trackVisualizerChanged)

    Q_PROPERTY(QString sourceRoot READ sourceRoot WRITE setSourceRoot NOTIFY sourceRootChanged)
    Q_PROPERTY(QString dockerImage READ dockerImage WRITE setDockerImage NOTIFY dockerImageChanged)
    Q_PROPERTY(QString aresCommand READ aresCommand WRITE setAresCommand NOTIFY aresCommandChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString log READ log NOTIFY logChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString lastRom READ lastRom NOTIFY lastRomChanged)
    Q_PROPERTY(QString audioFilters READ audioFilters CONSTANT)

  public:
    explicit Backend(QObject *parent = nullptr);
    void setBatchMode(bool batch)
    {
        m_batch = batch;
    }

    bool loadProjectPath(const QString &path);

    Q_INVOKABLE bool createProject(const QUrl &dir);
    Q_INVOKABLE bool openProject(const QUrl &dir);
    Q_INVOKABLE void setSourceRootUrl(const QUrl &dir);
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool saveBundle(const QUrl &file);
    Q_INVOKABLE bool openBundle(const QUrl &file);
    Q_INVOKABLE QString addGenre(const QString &name);
    Q_INVOKABLE void discardChanges();

    Q_INVOKABLE void importCover(const QUrl &file);
    Q_INVOKABLE void importAudio(const QUrl &file);
    Q_INVOKABLE int importTracks(const QVariantList &files);
    Q_INVOKABLE int importPaths(const QVariantList &files);
    Q_INVOKABLE int importTracksFolder(const QUrl &folder);
    Q_INVOKABLE void importArtwork(const QUrl &file);
    Q_INVOKABLE void previewCurrent();

    Q_INVOKABLE void addCredit();
    Q_INVOKABLE void removeCredit(int index);
    Q_INVOKABLE void setCredit(int index, const QString &role, const QString &name);
    Q_INVOKABLE void addNote();
    Q_INVOKABLE void removeNote(int index);
    Q_INVOKABLE void moveNote(int from, int to);
    Q_INVOKABLE void setNoteField(int index, const QString &field, const QString &value);
    Q_INVOKABLE void importNoteImage(int index, const QUrl &file);
    Q_INVOKABLE void addExtra();
    Q_INVOKABLE void removeExtra(int index);
    Q_INVOKABLE void moveExtra(int from, int to);
    Q_INVOKABLE void setExtraField(int index, const QString &field, const QString &value);
    Q_INVOKABLE void importExtraSource(int index, const QUrl &file);
    Q_INVOKABLE void importExtraIcon(int index, const QUrl &file);
    Q_INVOKABLE void addExtraAssets(int index, const QVariantList &files);
    Q_INVOKABLE void removeExtraAsset(int index, int asset);
    Q_INVOKABLE void removeTrack(int index);
    Q_INVOKABLE void moveTrack(int from, int to);

    Q_INVOKABLE bool build();
    Q_INVOKABLE bool buildImage();
    Q_INVOKABLE void runAres();
    Q_INVOKABLE void openOutput();
    Q_INVOKABLE QString estimate() const;
    Q_INVOKABLE QVariantMap storageEstimate() const;

    QString projectDir() const
    {
        return m_project.dir;
    }
    QString projectName() const;
    bool hasProject() const
    {
        return !m_project.dir.isEmpty();
    }
    bool dirty() const
    {
        return m_dirty;
    }
    bool darkMode() const
    {
        return m_darkMode;
    }
    QString version() const;

    QString kind() const
    {
        return m_project.kind;
    }
    QString title() const
    {
        return m_project.title;
    }
    QString artist() const
    {
        return m_project.artist;
    }
    int year() const
    {
        return m_project.year;
    }
    QString genre() const
    {
        return m_project.genre;
    }
    QStringList genres() const
    {
        return m_genreDb.all();
    }
    QString description() const
    {
        return m_project.description;
    }
    QString romName() const;
    QString resolution() const;
    QUrl coverUrl() const;
    QVariantList credits() const;
    QVariantList notes() const;
    QVariantList extras() const;
    QString themeBg() const;
    QString themeFg() const;
    QString themeAccent() const;

    TrackListModel *tracksModel()
    {
        return m_model;
    }
    int trackCount() const
    {
        return static_cast<int>(m_project.tracks.size());
    }
    int currentTrack() const
    {
        return m_currentTrack;
    }
    QString trackTitle() const;
    QString trackAudio() const;
    QString trackArtwork() const;
    QString trackDuration() const;
    QString trackLyrics() const;
    QUrl trackArtUrl() const;
    QString trackPreset() const;
    QString trackColor1() const;
    QString trackColor2() const;
    QString trackPlugin() const;

    QString sourceRoot() const
    {
        return m_sourceRoot;
    }
    QString dockerImage() const
    {
        return m_dockerImage;
    }
    QString aresCommand() const
    {
        return m_aresCommand;
    }
    bool busy() const
    {
        return m_busy;
    }
    QString log() const
    {
        return m_log;
    }
    QString statusMessage() const
    {
        return m_status;
    }
    QString lastRom() const
    {
        return m_lastRom;
    }
    QString audioFilters() const;

  public slots:
    void setDarkMode(bool value);
    void setKind(const QString &value);
    void setTitle(const QString &value);
    void setArtist(const QString &value);
    void setYear(int value);
    void setGenre(const QString &value);
    void setDescription(const QString &value);
    void setRomName(const QString &value);
    void setResolution(const QString &value);
    void setThemeBg(const QString &value);
    void setThemeFg(const QString &value);
    void setThemeAccent(const QString &value);
    void setCurrentTrack(int index);
    void setTrackTitle(const QString &value);
    void setTrackLyrics(const QString &value);
    void setTrackPreset(const QString &value);
    void setTrackColor1(const QString &value);
    void setTrackColor2(const QString &value);
    void setTrackPlugin(const QString &value);
    void setSourceRoot(const QString &value);
    void setDockerImage(const QString &value);
    void setAresCommand(const QString &value);

  signals:
    void projectChanged();
    void projectNameChanged();
    void dirtyChanged();
    void darkModeChanged();
    void kindChanged();
    void titleChanged();
    void artistChanged();
    void yearChanged();
    void genreChanged();
    void genresChanged();
    void descriptionChanged();
    void romNameChanged();
    void resolutionChanged();
    void coverChanged();
    void creditsChanged();
    void notesChanged();
    void extrasChanged();
    void themeChanged();
    void tracksChanged();
    void currentTrackChanged();
    void currentTrackDataChanged();
    void trackVisualizerChanged();
    void sourceRootChanged();
    void dockerImageChanged();
    void aresCommandChanged();
    void busyChanged();
    void logChanged();
    void statusMessageChanged();
    void lastRomChanged();
    void buildFinished(bool success);
    void imageBuildFinished(bool success);
    void errorOccurred(const QString &message);

  private:
    Track *current();
    const Track *current() const;
    void markDirty();
    void setStatus(const QString &message);
    void fail(const QString &message);
    void applyThemeColor(const char *key, const QString &value);
    void refreshDurations();
    void reloadAll(bool keepDirty = false);
    QString importFile(const QString &src, const QString &subdir, const QString &base);
    QString importAudioFile(const QString &src);
    static QString wavDuration(const QString &path);
    static bool wavInfo(const QString &path, double *seconds, int *rate, int *channels, int *bits = nullptr);
    void loadSettings();
    void appendLog(const QString &text);
    void finishBuild(bool success);
    void finishImageBuild(bool success);
    void copyRom();
    void writeAudioTags();
    bool writeBundle(const QString &path);

    Project m_project;
    GenreDb m_genreDb;
    TrackListModel *m_model;
    int m_currentTrack = -1;
    bool m_dirty = false;
    bool m_darkMode = true;
    bool m_batch = false;
    bool m_busy = false;
    bool m_buildSignaled = false;
    bool m_imageBuild = false;
    QString m_sourceRoot;
    QString m_dockerImage;
    QString m_aresCommand;
    QString m_log;
    QString m_status = QStringLiteral("Ready");
    QString m_lastRom;
    QString m_bundlePath;
    QProcess *m_build;
};
