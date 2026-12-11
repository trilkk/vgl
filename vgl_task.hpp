#ifndef VGL_TASK_HPP
#define VGL_TASK_HPP

#include "vgl_fence.hpp"
#include "vgl_unique_ptr.hpp"

namespace vgl
{

namespace detail
{

/// Base class for task.
///
/// Only exists for virtual destruction and bointer type.
class TaskBase
{
public:
    /// Default constructor.
    TaskBase() = default;

    /// Virtual destructor.
    virtual ~TaskBase()
    {
    }

    /// Deleted copy constructor.
    TaskBase(const TaskBase&) = delete;
    /// Deleted move constructor.
    TaskBase(TaskBase&&) = delete;
    /// Deleted copy operator.
    TaskBase& operator=(const TaskBase&) = delete;
    /// Deleted copy operator.
    TaskBase& operator=(TaskBase&&) = delete;

public:
    /// Run function.
    virtual void operator()() = 0;
};

/// TaskBase unique pointer type.
using TaskBaseUptr = unique_ptr<TaskBase>;

/// \cond
void internal_fence_data_signal(detail::FenceData&);
/// \endcond

}

/// Task abstraction.
///
/// Virtual base class.
template<typename T> class Task : public TaskBase
{
private:
    /// Pointer to internal fence state to release if set.
    detail::FenceData<T>* m_fence_data = nullptr;

protected:
    /// Constructor.
    ///
    /// \param fence Fence data.
    /// \param func Function for execution.
    /// \param params Parameters to the function.
    constexpr explicit Task(detail::FenceData<T>* fence = nullptr) noexcept :
        m_fence_data(fence)
    {
    }

    /// Destructor.
    ~Task()
    {
        if(m_fence_data)
        {
            detail::internal_fence_data_signal(*m_fence_data);
        }
    }

public:
    /// Virtual function.
    ///
    /// \return Run function return value (if any).
    virtual T run() = 0;

public:
    /// TaskBase::runTask() implementation.
    void operator()() override
    {
        if constexpr(is_void<T>::value)
        {
            run();
            if(m_fence_data)
            {
                detail::internal_fence_data_signal(*m_fence_data);
                m_fence_data = nullptr;
            }
        }
        else
        {
            if(m_fence_data)
            {
                m_fence_data->setReturnValue(run());
                m_fence_data = nullptr;
            }
            else
            {
#if defined(VGL_USE_LD) && defined(DEBUG)
                std::cerr << "Task::operator(): unhandled return value '" << run() << "'" << std::endl;
#else
                run();
#endif
            }
        }
    }
};

}

#endif
