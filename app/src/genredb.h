// SPDX-License-Identifier: MIT
#pragma once

#include <QStringList>

// Small per-user SQLite store of available genre tags.
class GenreDb {
  public:
    GenreDb();
    ~GenreDb();

    QStringList all() const
    {
        return m_names;
    }
    QString add(const QString &name);

  private:
    void seed();
    QStringList m_names;
    QString m_connection;
};
