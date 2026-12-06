// SPDX-License-Identifier: MIT
#include "genredb.h"

#include <QDir>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

namespace {

// Book title case: capitalize major words and each hyphen/slash/ampersand segment,
// keep articles and short prepositions lower unless first or last.
QString titleCase(const QString &text)
{
    static const QSet<QString> minor = {
        QStringLiteral("a"),    QStringLiteral("an"),   QStringLiteral("the"),  QStringLiteral("and"),
        QStringLiteral("but"),  QStringLiteral("or"),   QStringLiteral("nor"),  QStringLiteral("for"),
        QStringLiteral("yet"),  QStringLiteral("so"),   QStringLiteral("as"),   QStringLiteral("at"),
        QStringLiteral("by"),   QStringLiteral("in"),   QStringLiteral("of"),   QStringLiteral("on"),
        QStringLiteral("per"),  QStringLiteral("to"),   QStringLiteral("up"),   QStringLiteral("via"),
        QStringLiteral("with"), QStringLiteral("from"), QStringLiteral("into"), QStringLiteral("over"),
        QStringLiteral("upon"), QStringLiteral("vs"),
    };
    static const QSet<QString> acronyms = {
        QStringLiteral("idm"),
        QStringLiteral("r&b"),
        QStringLiteral("dj"),
        QStringLiteral("uk"),
        QStringLiteral("us"),
        QStringLiteral("edm"),
    };

    const QStringList words = text.simplified().split(QLatin1Char(' '));
    QStringList out;
    for (int i = 0; i < words.size(); ++i) {
        const QString lower = words[i].toLower();
        if (acronyms.contains(lower)) {
            out << lower.toUpper();
        } else if (i > 0 && i < words.size() - 1 && minor.contains(lower)) {
            out << lower;
        } else {
            QString cap;
            bool start = true;
            for (const QChar c : lower) {
                cap += start && c.isLetter() ? c.toUpper() : c;
                if (c == QLatin1Char('-') || c == QLatin1Char('/') || c == QLatin1Char('&')) start = true;
                else if (c.isLetterOrNumber()) start = false;
            }
            out << cap;
        }
    }
    return out.join(QLatin1Char(' '));
}

struct Seed {
    const char *parent;
    const char *name;
};

// Broad genres followed by common subgenres, in the flat tag style Bandcamp uses.
const Seed kSeeds[] = {
    {"", "acoustic"},
    {"", "alternative"},
    {"", "ambient"},
    {"", "audiobook"},
    {"", "blues"},
    {"", "classical"},
    {"", "comedy"},
    {"", "country"},
    {"", "dance"},
    {"", "electronic"},
    {"", "experimental"},
    {"", "fitness"},
    {"", "folk"},
    {"", "funk"},
    {"", "hip-hop/rap"},
    {"", "jazz"},
    {"", "kids"},
    {"", "latin"},
    {"", "metal"},
    {"", "pop"},
    {"", "punk"},
    {"", "r&b/soul"},
    {"", "reggae"},
    {"", "rock"},
    {"", "soundtrack"},
    {"", "spoken word"},
    {"", "world"},

    {"electronic", "house"},
    {"electronic", "techno"},
    {"electronic", "trance"},
    {"electronic", "drum & bass"},
    {"electronic", "dubstep"},
    {"electronic", "breakbeat"},
    {"electronic", "jungle"},
    {"electronic", "idm"},
    {"electronic", "downtempo"},
    {"electronic", "trip-hop"},
    {"electronic", "synthwave"},
    {"electronic", "vaporwave"},
    {"electronic", "lo-fi"},
    {"electronic", "bass"},
    {"electronic", "garage"},
    {"electronic", "electro"},
    {"electronic", "chillout"},

    {"rock", "indie rock"},
    {"rock", "post-rock"},
    {"rock", "shoegaze"},
    {"rock", "garage rock"},
    {"rock", "math rock"},
    {"rock", "emo"},
    {"rock", "grunge"},
    {"rock", "psychedelic"},

    {"metal", "black metal"},
    {"metal", "death metal"},
    {"metal", "doom metal"},
    {"metal", "thrash metal"},
    {"metal", "progressive metal"},
    {"metal", "sludge metal"},
    {"metal", "power metal"},

    {"punk", "hardcore punk"},
    {"punk", "post-punk"},
    {"punk", "pop punk"},
    {"punk", "crust punk"},
    {"punk", "ska punk"},

    {"hip-hop/rap", "boom bap"},
    {"hip-hop/rap", "trap"},
    {"hip-hop/rap", "drill"},
    {"hip-hop/rap", "conscious hip-hop"},
    {"hip-hop/rap", "instrumental hip-hop"},
    {"hip-hop/rap", "lo-fi hip-hop"},
    {"hip-hop/rap", "phonk"},

    {"pop", "indie pop"},
    {"pop", "synth pop"},
    {"pop", "dream pop"},
    {"pop", "art pop"},
    {"pop", "electropop"},
    {"pop", "city pop"},

    {"folk", "indie folk"},
    {"folk", "americana"},
    {"folk", "singer-songwriter"},
    {"folk", "bluegrass"},
    {"folk", "freak folk"},

    {"country", "alt-country"},
    {"country", "outlaw country"},
    {"country", "country rock"},

    {"r&b/soul", "neo-soul"},
    {"r&b/soul", "motown"},
    {"r&b/soul", "contemporary r&b"},

    {"jazz", "bebop"},
    {"jazz", "fusion"},
    {"jazz", "free jazz"},
    {"jazz", "smooth jazz"},
    {"jazz", "bossa nova"},

    {"classical", "contemporary classical"},
    {"classical", "chamber music"},
    {"classical", "orchestral"},
    {"classical", "choral"},
    {"classical", "opera"},

    {"soundtrack", "film score"},
    {"soundtrack", "video game music"},
    {"soundtrack", "stage musical"},

    {"world", "afrobeat"},
    {"world", "latin jazz"},
    {"world", "salsa"},
    {"world", "dub"},
    {"world", "dancehall"},
    {"world", "celtic"},
    {"world", "klezmer"},

    {"experimental", "noise"},
    {"experimental", "drone"},
    {"experimental", "avant-garde"},
    {"experimental", "musique concrète"},
    {"experimental", "field recording"},
};

} // namespace

GenreDb::GenreDb()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    m_connection = QStringLiteral("genres");

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    db.setDatabaseName(QDir(dir).filePath(QStringLiteral("genres.db")));
    if (!db.open()) return;

    QSqlQuery q(db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS genres ("
                          "name TEXT PRIMARY KEY, parent TEXT)"));
    q.exec(QStringLiteral("SELECT COUNT(*) FROM genres"));
    if (q.next() && q.value(0).toInt() == 0) seed();

    // Older databases stored lowercase tags; upgrade them in place.
    QList<QPair<QString, QString>> rows;
    q.exec(QStringLiteral("SELECT name, parent FROM genres"));
    while (q.next())
        rows.append({q.value(0).toString(), q.value(1).toString()});
    if (!rows.isEmpty()) {
        QSqlQuery ins(db), del(db), upd(db);
        ins.prepare(QStringLiteral("INSERT OR IGNORE INTO genres (name, parent) VALUES (?, ?)"));
        del.prepare(QStringLiteral("DELETE FROM genres WHERE name = ?"));
        upd.prepare(QStringLiteral("UPDATE genres SET parent = ? WHERE name = ?"));
        db.transaction();
        for (const auto &row : rows) {
            const QString name = titleCase(row.first);
            const QString parent = row.second.isEmpty() ? QString() : titleCase(row.second);
            if (name == row.first && parent == row.second) continue;
            if (name != row.first) {
                ins.addBindValue(name);
                ins.addBindValue(parent.isEmpty() ? QVariant() : parent);
                ins.exec();
                del.addBindValue(row.first);
                del.exec();
            } else {
                upd.addBindValue(parent.isEmpty() ? QVariant() : parent);
                upd.addBindValue(name);
                upd.exec();
            }
        }
        db.commit();
    }

    q.exec(QStringLiteral("SELECT name FROM genres ORDER BY name"));
    while (q.next())
        m_names.append(q.value(0).toString());
}

GenreDb::~GenreDb()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen()) db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

void GenreDb::seed()
{
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO genres (name, parent) VALUES (?, ?)"));
    for (const Seed &s : kSeeds) {
        q.addBindValue(titleCase(QString::fromUtf8(s.name)));
        q.addBindValue(s.parent[0] ? titleCase(QString::fromUtf8(s.parent)) : QVariant());
        q.exec();
    }
}

QString GenreDb::add(const QString &name)
{
    QString tag = titleCase(name);
    if (tag.isEmpty()) return QString();

    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO genres (name, parent) VALUES (?, NULL)"));
    q.addBindValue(tag);
    if (!q.exec()) return QString();

    if (!m_names.contains(tag)) {
        m_names.append(tag);
        m_names.sort(Qt::CaseInsensitive);
    }
    return tag;
}
