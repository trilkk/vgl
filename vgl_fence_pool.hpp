#ifndef VGL_FENCE_POOL_HPP
#define VGL_FENCE_POOL_HPP

#include "vgl_fence.hpp"
#include "vgl_queue.hpp"

namespace vgl
{

namespace detail
{

/// Fence access mutex.
///
/// All fence data access goes through the same mutex.
///
/// Guarding fence access is cheaper than creating new fences.
class FencePoolAccess
{
private:
    /// Internal mutex for guarding the fence access.
    static Mutex g_fence_mutex;

public:
    /// Lock the fence mutex.
    ///
    /// \return Scoped acquire.
    static ScopedAcquire lock()
    {
        return ScopedAcquire(g_fence_mutex);
    }
};

/// Pool for holding fence data by type.
///
/// Hides the internal implementation from task dispatcher.
template<typename T> class FencePool
{
private:
    /// Accessor for the fence data.
    ///
    /// Avoids static initialization/construction dilemma.
    static queue<unique_ptr<FenceData<T>>& get_pool()
    {
        static queue<unique_ptr<FenceData<T>> internal_queue;
        return internal_queue;
    }

public:
    /// Destructor.
    ~FencePool()
    {
#if defined(VGL_USE_LD)
        while(!m_pool.empty())
        {
            FenceData* data = m_pool.front();
            VGL_ASSERT(data);
            delete data;
            m_pool.pop();
        }
#endif
    }

public:
    /// Is the fence pool empty?
    ///
    /// \return True if empty, false otherwise.
    constexpr bool empty() noexcept
    {
        return m_pool.empty();
    }

    /// Acquire fence data.
    ///
    /// \return Fence data.
    unique_ptr<FenceData<T>> acquire()
    {
        auto sa = FencePoolAccess::lock();
        auto& pool = get_pool();
        if(m_pool.empty())
        {
            return new FenceData<T>();
        }
        auto ret = move(m_pool.front());
        m_pool.pop();
        VGL_ASSERT(ret);
        return ret;
    }

    /// Release fence data back to the pool.
    ///
    /// \param op Fence data to release.
    void emplace(unique_ptr<FenceData<T>> op)
    {
        VGL_ASSERT(op);
        auto sa = FencePoolAccess::lock();
        auto& pool = get_pool();
        m_pool.emplace(move(op));
    }
};

}

}

#if !defined(VGL_USE_LD)
#include "vgl_fence_pool.cpp"
#endif

#endif
