#ifndef VGL_SHARED_PTR_HPP
#define VGL_SHARED_PTR_HPP

#include <atomic>

#include "vgl_unique_ptr.hpp"

namespace vgl
{

namespace detail
{

/// Container class for shared_ptr storage.
///
/// Tracks the actual pointer among strong and weak reference counters.
///
/// Strong references combined own one weak reference, that will be ticked down when the last shared reference goes to
/// zero. This means weak references decrementing the counter do not need to check the strong reference.
template<typename T> class SharedPtrStorage
{
private:
    /// Internal pointer.
    T* m_ptr = nullptr;

    /// Number of strong references.
    ///
    /// Always starts at 1, it is not possible to create the storage over nullptr.
    std::atomic<unsigned> m_strong_count = 1;

    /// Number of weak references.
    ///
    /// Always starts at 1, it is not possible to create the storage over nullptr.
    std::atomic<unsigned> m_weak_count = 1;

public:
    /// Constructor.
    ///
    /// \param op Pointer contents.
    constexpr explicit SharedPtrStorage(T* op) :
        m_ptr(op)
    {
        if(!op)
        {
            VGL_THROW_RUNTIME_ERROR("SharedPtrStorage(): valid pointer required");
        }
    }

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
        auto remaining = m_strong_count.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (remaining <= 0)
        {
            delete m_ptr;
#if defined(VGL_USE_LD) && defined(DEBUG)
            // Clearing the pointer does not matter since it should be impossible to reference afterwards.
            m_ptr = nullptr;
#endif
            return decrementWeak();
        }
    }

    /// Decrement weak reference count.
    ///
    /// Only one thread may receive zero from the decrement, so the deletion is safe.
    ///
    /// \return True if the storage should be deleted, false otherwise.
    bool decrementWeak()
    {
        auto remaining = m_weak_count.fetch_sub(1, std::memory_order_acq_rel) - 1;
        return (remaining <= 0);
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
        m_strong_count.fetch_add(1, std::memory_order_relaxed);
    }

    /// Increment weak reference count.
    void incrementWeak()
    {
        m_weak_count.fetch_add(1, std::memory_order_relaxed);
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
            // Perform atomic compare-and-exchange.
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
};

}

/// Shared pointer.
///
/// Holds a local copy of the pointer to remove indirection.
template<typename T> class shared_ptr
{
private:
    /// Internal pointer.
    T* m_ptr = nullptr;

    /// Pointer to storage.
    SharedPtrStorage* m_storage = nullptr;

public:
    /// Default constructor.
    constexpr shared_ptr() = default;

    /// Constructor.
    ///
    /// \param op Pointer.
    shared_ptr(T* op) :
        m_ptr(op)
    {
        if(op)
        {
            m_storage = new SharedPtrStorage(op);
        }
    }

    /// Constructor from nullptr.
    constexpr shared_ptr(const nullptr_t&) noexcept
    {
    }

    /// Constructor.
    ///
    /// Adapts existing storage as it stands, only for weak_ptr.
    ///
    /// \param op Pointer to storage. Must have been incremented.
    constexpr shared_ptr(SharedPtrStorage& op) :
        m_ptr(op.get()),
        m_storage(&op)
    {
    }

    /// Copy constructor.
    ///
    /// \param op Source.
    shared_ptr(const shared_ptr& op) :
        m_ptr(op.m_ptr),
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
    constexpr shared_ptr(shared_ptr&& op) :
        m_ptr(op.m_ptr)
        m_storage(op.m_storage)
    {
        op.m_storage = nullptr;
    }

    /// Destructor.
    ~shared_ptr()
    {
        destruct();
    }

private:
    /// Access check.
    void accessCheck()
    {
#if defined(VGL_USE_LD) && defined(DEBUG)
        if(!m_ptr)
        {
            VGL_THROW_RUNTIME_ERROR("dereferencing empty shared_ptr");
        }
#endif
    }

    /// Internal destructor.
    void destruct()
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
    /// \return Referenced pointer.
    constexpr T* get() const
    {
        return m_ptr;
    }

    /// Accessor.
    ///
    /// \return Referenced storage.
    constexpr SharedPtrStorage* getStorage() const
    {
        return m_storage;
    }

    /// Releases the shared pointer.
    void reset()
    {
        destruct();
        m_ptr = nullptr;
        m_storage = nullptr;
    }

public:
    /// Pointer operator.
    ///
    /// \return Pointer.
    constexpr T* operator->() const noexcept
    {
        accessCheck();
        return m_ptr;
    }

    /// Dereference operator.
    ///
    /// \return Dereferenced contents.
    constexpr T& operator*() noexcept
    {
        accessCheck();
        return *m_ptr;
    }
    /// Dereference operator.
    ///
    /// \return Dereferenced contents.
    constexpr const T& operator*() const noexcept
    {
        accessCheck();
        return *m_ptr;
    }

    /// Copy operator.
    ///
    /// \param op Source.
    shared_ptr& operator=(const shared_ptr& op)
    {
        destruct();
        m_ptr = op.m_ptr;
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
    constexpr shared_ptr& operator=(shared_ptr&& op)
    {
        destruct();
        m_ptr = op.m_ptr;
        m_storage = op.m_storage;
        op.m_storage = nullptr;
        return *this;
    }

    /// Nullptr assignment.
    ///
    /// \param op unique_ptr.
    shared_ptr& operator=(unique_ptr<T>&& op)
    {
        destruct();
        m_ptr = op.release();
        m_storage = m_ptr ? new SharedPtrStorage(m_ptr) : nullptr;
        return *this;
    }

    /// Nullptr assignment.
    shared_ptr& operator=(const nullptr_t&)
    {
        reset();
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
    /// \param op Shared pointer.
    weak_ptr(const shared_ptr<T>& op) :
        m_storage(op.getStorage())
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
            m_storage->incrementWeak();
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
        destruct();
    }

private:
    /// Internal destructor.
    void destruct()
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

    /// Releases the weak pointer.
    void reset()
    {
        destruct();
        m_storage = nullptr;
    }

public:
    /// Copy operator.
    ///
    /// \param op Source.
    weak_ptr& operator=(const weak_ptr& op)
    {
        destruct();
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
        destruct();
        m_storage = op.m_storage;
        op.m_storage = nullptr;
        return *this;
    }
};

}

#endif
