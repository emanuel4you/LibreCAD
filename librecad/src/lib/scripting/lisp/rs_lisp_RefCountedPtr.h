/*******************************************************************************
*
 This file is part of the LibreCAD project, a 2D CAD program

 Copyright (C) 2025 LibreCAD.org
 Copyright (C) 2025 emanuel

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 ******************************************************************************/

#ifndef INCLUDE_RS_LISP_REFCOUNTEDPTR_H
#define INCLUDE_RS_LISP_REFCOUNTEDPTR_H

#ifdef DEVELOPER

#include "rs_lisp_debug.h"

#include <cstddef>
#include <type_traits>
#include <utility>

class RefCounted {
public:
    RefCounted() : m_refCount(0) { }
    virtual ~RefCounted() = default;

    RefCounted(const RefCounted&) = delete;
    RefCounted& operator=(const RefCounted&) = delete;

    const RefCounted* acquire() const { ++m_refCount; return this; }
    int release() const { return --m_refCount; }
    int refCount() const { return m_refCount; }

private:
    mutable int m_refCount;
};

template<class T>
class RefCountedPtr {
public:
    RefCountedPtr() noexcept : m_object(nullptr) { }

    RefCountedPtr(T* object) noexcept : m_object(nullptr) {
        acquire(object);
    }

    RefCountedPtr(const RefCountedPtr& rhs) noexcept : m_object(nullptr) {
        acquire(rhs.m_object);
    }

    // Implizites Upcasting für abgeleitete Typen (z. B. lclList* -> lclValuePtr)
    template<class U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountedPtr(const RefCountedPtr<U>& rhs) noexcept : m_object(nullptr) {
        acquire(rhs.ptr());
    }

    // Move-Konstruktor: spart acquire() + release()
    RefCountedPtr(RefCountedPtr&& rhs) noexcept : m_object(rhs.m_object) {
        rhs.m_object = nullptr;
    }

    template<class U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>>
    RefCountedPtr(RefCountedPtr<U>&& rhs) noexcept : m_object(rhs.m_object) {
        rhs.m_object = nullptr;
    }

    ~RefCountedPtr() {
        release();
    }

    RefCountedPtr& operator=(const RefCountedPtr& rhs) noexcept {
        if (this != &rhs) {
            acquire(rhs.m_object);
        }
        return *this;
    }

    RefCountedPtr& operator=(RefCountedPtr&& rhs) noexcept {
        if (this != &rhs) {
            release();
            m_object = rhs.m_object;
            rhs.m_object = nullptr;
        }
        return *this;
    }

    RefCountedPtr& operator=(T* object) noexcept {
        if (m_object != object) {
            acquire(object);
        }
        return *this;
    }

    RefCountedPtr& operator=(std::nullptr_t) noexcept {
        release();
        m_object = nullptr;
        return *this;
    }

    bool operator==(const RefCountedPtr& rhs) const noexcept {
        return m_object == rhs.m_object;
    }

    bool operator!=(const RefCountedPtr& rhs) const noexcept {
        return m_object != rhs.m_object;
    }

    bool operator==(std::nullptr_t) const noexcept {
        return m_object == nullptr;
    }

    bool operator!=(std::nullptr_t) const noexcept {
        return m_object != nullptr;
    }

    operator bool() const noexcept {
        return m_object != nullptr;
    }

    T* operator->() const noexcept { return m_object; }
    T& operator*() const noexcept  { return *m_object; }
    T* ptr() const noexcept        { return m_object; }

private:
    template<class U>
    friend class RefCountedPtr;

    void acquire(T* object) noexcept {
        if (object != nullptr) {
            object->acquire();
        }
        release();
        m_object = object;
    }

    void release() noexcept {
        if (m_object != nullptr && m_object->release() == 0) {
            delete m_object;
        }
        m_object = nullptr;
    }

    T* m_object;
};

#endif // DEVELOPER

#endif // INCLUDE_RS_LISP_REFCOUNTEDPTR_H
