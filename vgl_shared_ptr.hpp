#ifndef VGL_SHARED_PTR_HPP
#define VGL_SHARED_PTR_HPP

#include <atomic>

#include "vgl_cstddef.hpp"
#include "vgl_realloc.hpp"

namespace vgl
{

namespace detail
{

/// Container class for shared_ptr storage.
///
/// Tracks the actual pointer among strong and weak reference counters.
template<typename T> class SharedPtrStorage
{
private:
    /// Internal pointer.
    T* m_ptr = nullptr;

    /// Number of strong references.
    std::atomic<int> m_strong_count = 0;

    /// Number of weak references.
    std::atomic<int> m_weak_count = 0;

public:
    /// Constructor.
    /// \param ptr Pointer contents.
    constexpr explicit SharedPtrStorage(T* ptr) :
        m_ptr(ptr),
        m_strong_count(1)
    {
    }

private:
    /// Deleted copy constructor.
    SharedPtrStorage(const SharedPtrStorage&) = delete;
    /// Deleted move constructor.
    SharedPtrStorage(SharedPtrStorage&&) = delete;
    /// Deleted copy operator.
    SharedPtrStorage& operator=(const SharedPtrStorage&) = delete;
    /// Deleted move operator.
    SharedPtrStorage& operator=(SharedPtrStorage&&) = delete;

public:
    /// Decrement strong reference count.
    ///
    /// Only one thread may receive zero from the decrement, so the deletion is safe.
    ///
    /// \return True if the storage should be deleted, false otherwise.
    bool decrementStrong()
    {
        const auto remaining = --m_strong_count;
        if (!remaining)
        {
            delete m_ptr;
            m_ptr = nullptr;
            return (m_weak_count <= 0);
        }
    }

    /// Decrement weak reference count.
    ///
    /// Only one thread may receive zero from the decrement, so the deletion is safe.
    ///
    /// \return True if the storage should be deleted, false otherwise.
    void decrementWeak()
    {
        const auto remaining = --m_weak_count;
        if (!remaining)
        {
            return (m_strong_count <= 0);
        }
    }

    /// Accessor.
    ///
    /// \return Contained pointer.
    constexpr T* get() const
    {
        return m_ptr;
    }

    /// Gets the strong count.
    ///
    /// \return Strong reference count.
    int getStrongCount() const
    {
        return m_strong_count;
    }

    /// Increment strong reference count.
    void incrementStrong()
    {
        ++m_strong_count;
    }

    /// Attempt to increment the strong reference count.
    ///
    /// \return True if the contained value was still valid and is now incremented, false otherwise.
    bool tryIncrementStrong()
    {
        auto strong_count = m_strong_count.load(std::memory_order_relaxed);
        for(;;)
        {
            /// Usage count was zero.
            if(!strong_count)
            {
                return false;
            }
            // Compare strong count to the value read.
            auto attempt = m_strong_count.compare_exchange_weak(
                    strong_count,
                    strong_count + 1,
                    std::memory_order_acq_rel,
                    std::memory_order_relaxed);
            // Values were identical, and m_strong_count was still equal to strong_count loaded.
            // It is now replaced with strong_count + 1.
            if(attempt)
            {
                return true;
            }
            // Values were not identical, and the current value is now stored into strong_count.
            // Loop and try again.
        }
    }

    /// Increment weak reference count.
    void incrementWeak()
    {
        ++m_weak_count;
    }
};

}

/// Shared pointer.
template<typename T> class shared_ptr
{
private:
    /// Pointer to storage.
    SharedPtrStorage* m_storage = nullptr;

public:
    /// Default constructor.
    constexpr shared_ptr() = default;

    /// Constructor.
    ///
    /// \param ptr Pointer.
    shared_ptr(T* ptr) :
        m_storage(new SharedPtrStorage(ptr))
    {
    }

    /// Constructor.
    ///
    /// Adapts existing storage as it stands, only for weak_ptr.
    ///
    /// \param ptr Pointer.
    shared_ptr(SharedPtrStorage& storage) :
        m_storage(&storage)
    {
    }

    /// Copy constructor.
    ///
    /// \param op Source.
    shared_ptr(const shared_ptr& op) :
        m_storage(op.m_storage)
    {
        if(m_storage)
        {
            m_storage->incrementStrong();
        }
    }

    /// Move constructor.
    ///
    /// \param op Source.
    shared_ptr(shared_ptr&& op) :
        m_storage(op.m_storage)
    {
        op.m_storage = nullptr;
    }

    /// Destructor.
    ~shared_ptr()
    {
        if(m_storage)
        {
            if(m_storage->decrementStrong())
            {
                delete m_storage;
            }
        }
    }

public:
    /// Accessor.
    ///
    /// \return Referenced storage.
    SharedPtrStorage* getStorage() const
    {
        return m_storage;
    }

public:
    /// Pointer operator.
    ///
    /// \return Pointer.
    constexpr T* operator->() const noexcept
    {
        if(m_storage)
        {
            return m_storage->get();
        }
        return nullptr;
    }

    /// Dereference operator.
    ///
    /// \return Dereferenced contents.
    constexpr T& operator*() noexcept
    {
#if defined(VGL_USE_LD) && defined(DEBUG)
        if(!m_storage)
        {
            VGL_THROW_RUNTIME_ERROR("dereferencing empty shared_ptr");
        }
        if(!m_storage.get())
        {
            VGL_THROW_RUNTIME_ERROR("dereferencing expired shared_ptr");
        }
#endif
        return *(m_storage.get());
    }
    /// Dereference operator.
    ///
    /// \return Dereferenced contents.
    constexpr const T& operator*() const noexcept
    {
#if defined(VGL_USE_LD) && defined(DEBUG)
        if(!m_storage)
        {
            VGL_THROW_RUNTIME_ERROR("dereferencing empty shared_ptr");
        }
        if(!m_storage.get())
        {
            VGL_THROW_RUNTIME_ERROR("dereferencing expired shared_ptr");
        }
#endif
        return *(m_storage.get());
    }

    /// Copy operator.
    ///
    /// \param op Source.
    shared_ptr& operator=(const shared_ptr& op)
    {
        m_storage = op.m_storage;
        if(m_storage)
        {
            m_storage->incrementStrong();
        }
        return *this;
    }

    /// Move operator.
    ///
    /// \param op Source.
    shared_ptr& operator=(shared_ptr&& op)
    {
        m_storage = op.m_storage;
        op.m_storage = nullptr;
        return *this;
    }
};

/// Weak pointer.
template<typename T> class weak_ptr
{
private:
    /// Pointer to storage.
    SharedPtrStorage* m_storage = nullptr;

public:
    /// Constructor.
    constexpr weak_ptr() = default;

    /// Constructor.
    ///
    /// \param ptr Shared pointer.
    weak_ptr(const shared_ptr<T>& ptr) :
        m_storage(ptr.getStorage())
    {
        if(m_storage)
        {
            m_storage->incrementWeak();
        }
    }

    /// Copy constructor.
    ///
    /// \param op Source.
    weak_ptr(const weak_ptr& op) :
        m_storage(op.m_storage)
    {
        if(m_storage)
        {
            m_storage->incrementStrong();
        }
    }

    /// Move constructor.
    ///
    /// \param op Source.
    weak_ptr(weak_ptr&& op) :
        m_storage(op.m_storage)
    {
        op.m_storage = nullptr;
    }

    /// Destructor.
    ~weak_ptr()
    {
        if(m_storage)
        {
            if(m_storage->decrementWeak())
            {
                delete m_storage;
            }
        }
    }

public:
    /// Create a shared_ptr off this.
    ///
    /// \return Shared pointer, may or may not be valid.
    shared_ptr<T> lock() const
    {
        if(m_storage.tryIncrementStrong())
        {
            return shared_ptr<T>(m_storage);
        }
        return shared_ptr<T>();
    }

    /// Indicates if this is expired.
    ///
    /// \return True if expired, false otherwise.
    bool expired() const
    {
        if(m_storage)
        {
            return (m_storage.getStrongCount() <= 0);
        }
        return true;
    }

public:
    /// Copy operator.
    ///
    /// \param op Source.
    weak_ptr& operator=(const weak_ptr& op)
    {
        m_storage = op.m_storage;
        if(m_storage)
        {
            m_storage->incrementWeak();
        }
        return *this;
    }

    /// Move operator.
    ///
    /// \param op Source.
    weak_ptr& operator=(weak_ptr&& op)
    {
        m_storage = op.m_storage;
        op.m_storage = nullptr;
        return *this;
    }
};

}

#endif
