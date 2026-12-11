#ifndef VGL_FENCE_HPP
#define VGL_FENCE_HPP

#include "vgl_assert.hpp"
#include "vgl_cond.hpp"
#include "vgl_scoped_acquire.hpp"
#include "vgl_unique_ptr.hpp"

#if defined(VGL_USE_LD)
#include "vgl_throw_exception.hpp"
#include <iostream>
#endif

namespace vgl
{

/// \cond
class Fence;
/// \endcond

namespace detail
{

/// \cond
void* internal_fence_wait(Fence& op);
/// \endcond

/// Fence data base class.
///
/// Defines everything besides the return value.
class FenceDataBase
{
protected:
    /// Condition variable for this fence.
    Cond m_cond;

    /// Mutex this fence.
    Mutex m_mutex;

    /// Is the fence still active?
    bool m_active = true;

public:
    /// Default constructor.
    FenceDataBase() = default;

    /// Deleted copy constructor.
    FenceDataBase(const FenceDataBase&) = delete;
    /// Deleted move constructor.
    FenceDataBase(FenceDataBase&&) = delete;
    /// Deleted assignment.
    FenceDataBase& operator=(const FenceDataBase&) = delete;
    /// Deleted assignment.
    FenceDataBase& operator=(const FenceDataBase&) = delete;

public:
#if defined(VGL_USE_LD)
    /// Accessor.
    ///
    /// \return Internal implementation.
    constexpr Cond::cond_type* getCondImpl() const noexcept
    {
        return m_cond.getCondImpl();
    }
#endif

    /// Is the fence still active?
    ///
    /// \return True if fence is still active.
    constexpr bool isActive() const noexcept
    {
        return m_active;
    }
    /// Setter.
    ///
    /// \param op New active status flag.
    constexpr void setActive(bool op) noexcept
    {
        m_active = op;
    }

    /// Signal anyone waiting on the fence.
    void signal() const
    {
        m_cond.signal();
    }

    /// Wait on the fence.
    ///
    /// \param op Locked scope.
    void wait(const ScopedAcquire& op) const
    {
        m_cond.wait(op);
    }
};

/// Fence data base class with return value.
template<typename T, bool> class FenceDataTyped : public FenceDataBase
{
protected:
    /// Return value stored in the fence.
    T m_return_value;

public:
    /// Accessor.
    ///
    /// \return Return value stored in the fence data.
    constexpr T& getReturnValue() noexcept
    {
        return m_return_value;
    }
    /// Accessor.
    ///
    /// \return Return value stored in the fence data.
    constexpr const T& getReturnValue() const noexcept
    {
        return m_return_value;
    }

    /// Setter.
    ///
    /// \param op Return value.
    constexpr void setReturnValue(const T& op)
    {
        m_return_value = move(op);
    }
    /// Setter.
    ///
    /// \param op Return value.
    constexpr void setReturnValue(T&& op)
    {
        m_return_value = move(op);
    }
};

/// Fence data base class where std::is_void<T>()::value is true.
template<typename T, true> class FenceDataTyped : public FenceDataBase
{
};

/// Internal fence state.
template<typename T> class FenceData : public FenceDataTyped<T, is_void<T>::value>
{
public:
#if defined(VGL_USE_LD)
    /// Stream output operator.
    ///
    /// \param lhs Left-hand-side operand.
    /// \param rhs Right-hand-side operand.
    /// \return Output stream.
    friend std::ostream& operator<<(std::ostream& lhs, const FenceData& rhs)
    {
        return lhs << "FenceData(" << rhs.getCondImpl() << ")";
    }
#endif
};

/// Base class for fences using the fence data.
///
/// Must be non-typed to work with the task dispatcher.
class FenceBase
{
private:
    /// Deleted copy constructor.
    FenceBase(const FenceBase&) = delete;
    /// Deleted assignment.
    FenceBase& operator=(const FenceBase&) = delete;
};

}

/// Fence prevents execution from moving forward until someone has cleared it.
template<typename T> class Fence : public detail::FenceBase
{
private:
    /// Internal fence state.
    unique_ptr<detail::FenceData<T>> m_fence_data;

public:
    /// Constructor.
    ///
    /// \param op Mutex.
    constexpr explicit Fence(detail::FenceData<T>&& op) noexcept :
        m_fence_data(move(op))
    {
        VGL_ASSERT(m_fence_data);
    }

    /// Move constructor.
    ///
    /// \param other Source object.
    constexpr Fence(Fence&& other) noexcept :
        Fence(move(other.m_fence_data))
    {
    }

    /// Destructor.
    ~Fence()
    {
        destruct();
    }

private:
    /// Internal destructor.
    void destruct()
    {
        if(m_fence_data->isActive())
        {
            detail::internal_fence_wait(*this);
        }
        detail::FencePool<T>::emplace(move(m_fence_data));
    }

public:
    /// Wait until the fence has executed and get the return value.
    ///
    /// \return Return value from the function.
    T& getReturnValue()
    {
#if defined(VGL_USE_LD)
        if(!m_fence_data)
        {
            VGL_THROW_RUNTIME_ERROR("Fence::getReturnValue(): fence data has already been cleared");
        }
#endif
        detail::internal_fence_wait(*this);
        return m_fence_data->getReturnValue();
    }

    /// Signal anyone waiting on the fence.
    ///
    /// To be called by the task dispatcher.
    void signal() const
    {
        m_fence_data->signal();
    }

    /// Wait on the fence.
    ///
    /// To be called by the task dispatcher.
    ///
    /// \param op Locked scope.
    void wait(ScopedAcquire& op) const
    {
        m_fence_data->wait(op);
    }

public:
    /// Move operator.
    ///
    /// \param other Source object.
    /// \return This object.
    Fence& operator=(Fence&& other)
    {
        destruct();
        m_fence_data = move(other.m_fence_data);
        return *this;
    }

    /// Bool operator.
    ///
    /// \return Flag indicating if the fence is still active.
    constexpr operator bool() const noexcept
    {
        return m_fence_data->isActive();
    }


#if defined(VGL_USE_LD)
public:
    /// Stream output operator.
    ///
    /// \param lhs Left-hand-side operand.
    /// \param rhs Right-hand-side operand.
    /// \return Output stream.
    friend std::ostream& operator<<(std::ostream& lhs, const Fence& rhs)
    {
        return lhs << "Fence(" << rhs.m_fence_data->getCondImpl() << ")";
    }
#endif
};

}

#endif
