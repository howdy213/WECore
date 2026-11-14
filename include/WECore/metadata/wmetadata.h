/**
 * @file wmetadata.h
 * @brief Template class for key‑value metadata storage with per‑key defaults.
 *
 * WMetaData provides a dictionary‑like container that supports per‑key
 * defaults and import/export via QMap. A missing key resolves to T{} (or an
 * explicit caller fallback) — there is no global fallback value.
 *
 * @author howdy213
 * @date 2026-09-25
 * @version 2.1.0
 *
 * Copyright 2025-2026 howdy213
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#ifndef WMETADATA_H
#define WMETADATA_H

#include <QMap>
#include <QScopedPointer>
#include <QString>
#include <QStringList>
#include <QVariant>

#include "WECore/def/wedef.h"

namespace we {

/// Private data of WMetaData (d‑pointer pattern).
template <class T>
class WConfigPrivate
{
public:
    QMap<QString, T> map;         ///< User‑set key‑value pairs.
    QMap<QString, T> defaultMap;  ///< Per‑key fallback values.
};

/**
 * @brief Key‑value container with per‑key defaults and explicit missing semantics.
 *
 * value() resolves a key in order: user‑set value, per‑key default, then T{}
 * (or the caller‑supplied fallback). There is no global fallback value, so a
 * key that was never set and has no per‑key default yields T{}.
 */
template <class T = QVariant>
class WE_EXPORT WMetaData
{
    Q_DISABLE_COPY(WMetaData)

public:
    WMetaData();

    virtual ~WMetaData();

    /// True if @p key has a user‑set value.
    bool contains(const QString &key) const;

    /// True if @p key has a per‑key default.
    bool hasDefault(const QString &key) const;

    /// True if no user‑set values are stored.
    bool isEmpty() const;

    /// Returns the user value for @p key, else its per‑key default, else T{}.
    T value(const QString &key) const;

    /// Returns the user value for @p key, else its per‑key default, else @p fallback.
    T value(const QString &key, const T &fallback) const;

    /// Stores a user value; returns @c true if the key already existed (user value or default).
    bool setValue(const QString &key, const T &value);

    /// Sets the per‑key default; returns @c false if a user value already overrides it.
    bool setDefault(const QString &key, const T &value);

    /// Removes the user value of @p key; returns @c true if a user value was removed.
    bool remove(const QString &key);

    /// Removes all user‑set values (per‑key defaults are kept).
    void clear();

    /// Returns the keys that have a user‑set value.
    QStringList keys() const;

    /// Returns the keys that have a per‑key default.
    QStringList defaultKeys() const;

    /// Returns a copy of all user‑set key‑value pairs.
    QMap<QString, T> toMap() const;

protected:
    QScopedPointer<WConfigPrivate<T>> d; ///< Private data (d‑pointer).
};


// Template implementation


template <class T>
WMetaData<T>::WMetaData()
    : d(new WConfigPrivate<T>)
{
}

template <class T>
WMetaData<T>::~WMetaData() = default;

template <class T>
bool WMetaData<T>::contains(const QString &key) const
{
    return d->map.contains(key);
}

template <class T>
bool WMetaData<T>::hasDefault(const QString &key) const
{
    return d->defaultMap.contains(key);
}

template <class T>
bool WMetaData<T>::isEmpty() const
{
    return d->map.isEmpty();
}

template <class T>
T WMetaData<T>::value(const QString &key) const
{
    if (d->map.contains(key))
        return d->map.value(key);
    if (d->defaultMap.contains(key))
        return d->defaultMap.value(key);
    return T{};
}

template <class T>
T WMetaData<T>::value(const QString &key, const T &fallback) const
{
    if (d->map.contains(key))
        return d->map.value(key);
    if (d->defaultMap.contains(key))
        return d->defaultMap.value(key);
    return fallback;
}

template <class T>
bool WMetaData<T>::setValue(const QString &key, const T &value)
{
    const bool existed = d->map.contains(key) || d->defaultMap.contains(key);
    d->map.insert(key, value);
    return existed;
}

template <class T>
bool WMetaData<T>::setDefault(const QString &key, const T &value)
{
    d->defaultMap[key] = value;
    return !d->map.contains(key);
}

template <class T>
bool WMetaData<T>::remove(const QString &key)
{
    return d->map.remove(key) > 0;
}

template <class T>
void WMetaData<T>::clear()
{
    d->map.clear();
}

template <class T>
QStringList WMetaData<T>::keys() const
{
    return d->map.keys();
}

template <class T>
QStringList WMetaData<T>::defaultKeys() const
{
    return d->defaultMap.keys();
}

template <class T>
QMap<QString, T> WMetaData<T>::toMap() const
{
    return d->map;
}

} // namespace we

#endif // WMETADATA_H
