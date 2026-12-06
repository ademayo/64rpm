// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>

struct Credit {
    QString role;
    QString name;
};

struct Track {
    QString title;
    QString audio;      // relative to project dir
    QString lyrics;     // relative to project dir
    QString artwork;    // relative to project dir
    QString lyricsText; // editor buffer, written to lyrics on save
    QString duration;   // cached display value, not persisted
    QJsonObject raw;    // preserves unknown track keys
};

struct Note {
    QString title;
    QString text;
    QString image;   // relative to project dir
    QJsonObject raw; // preserves unknown note keys
};

struct Extra {
    QString id;
    QString title;
    QString type = QStringLiteral("app");
    QString source;     // relative to project dir
    QString icon;       // relative to project dir
    QStringList assets; // relative to project dir
    QJsonObject raw;
};

class Project {
  public:
    QString dir;
    QString kind = "single";
    QString title;
    QString artist;
    QString genre;
    QString description;
    QString cover;
    int year = 0;
    QList<Credit> credits;
    QList<Track> tracks;
    QList<Note> notes;
    QList<Extra> extras;
    QJsonObject theme;
    QJsonObject build;
    QJsonObject root; // preserves unknown top-level keys

    bool load(const QString &path, QString *error);
    bool save(QString *error);

    QString absPath(const QString &rel) const;
    QString relPath(const QString &abs) const;
    QString romName() const;

    static QString discoverRepoRoot();
    static QString sanitizeName(const QString &name);
};
