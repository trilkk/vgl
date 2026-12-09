#ifndef VGL_UNIQUE_PTR_HPP
#define VGL_UNIQUE_PTR_HPP

#include "vgl_cstddef.hpp"
#include "vgl_realloc.hpp"

namespace vgl
{

/// Replacement for std::unique_ptr.
template<typename T> class unique_ptr
{
private:
    /// Object pointer.
    T* m_ptr = nullptr;

private:
    /// Deleted copy constructor.
    unique_ptr(const unique_ptr<T>&) = delete;
    /// Deleted copy operator.
    unique_ptr<T>& operator=(const unique_ptr<T>&) = delete;

public:
    /// Default constructor.
    constexpr unique_ptr() noexcept = default;

    /// Constructor.
    ///
    /// \param op Pointer to take control of.
    constexpr explicit unique_ptr(T* op) :
        m_ptr(op)
    {
    }

    /// Move constructor.
    ///
    /// Transfers ownership.
    ///
    /// \param op Source.
    constexpr unique_ptr(unique_ptr<T>&& op) noexcept :
        m_ptr(op.release())
    {
    }

    /// Constructor from nullptr.
    constexpr unique_ptr(const nullptr_t&) noexcept
    {
    }

    /// Destructor.
    ~unique_ptr()
    {
        destruct();
    }

private:
    /// Internal destructor.
    void destruct()
    {
        delete m_ptr;
    }

public:
    /// Accessor.
    ///
    /// \return Referenced pointer.
    constexpr T* get() const noexcept
    {
        return m_ptr;
    }

    /// Release ownership, return released pointer.
    ///
    /// Should not be called by user.
    constexpr T* release() noexcept
    {
        T* ret = m_ptr;
        m_ptr = nullptr;
        return ret;
    }

    /// Replace contents.
    ///
    /// \param op New contents.
    void reset(T* op = nullptr)
    {
        destruct();
        m_ptr = op;
    }

public:
    /// Pointer operator.
    ///
    /// \return Pointer.
    constexpr T* operator->() const noexcept
    {
        return m_ptr;
    }

    /// Dereference operator.
    ///
    /// \return Dereferenced contents.
    constexpr T& operator*() noexcept
    {
        return *m_ptr;
    }
    /// Dereference operator.
    ///
    /// \return Dereferenced contents.
    constexpr const T& operator*() const noexcept
    {
        return *m_ptr;
    }

    /// Assignment operator.
    ///
    /// Takes ownership.
    ///
    /// \param op Source.
    /// \return This object.
    unique_ptr<T>& operator=(T *op)
    {
        reset(op);
        return *this;
    }

    /// Assignment from nullptr.
    ///
    /// Destroys the object.
    ///
    /// \return This object.
    unique_ptr<T>& operator=(const nullptr_t&)
    {
        reset();
        return *this;
    }

    /// Move operator.
    ///
    /// Transfers ownership.
    ///
    /// \param op Source.
    /// \return This object.
    unique_ptr<T>& operator=(unique_ptr<T>&& op) noexcept
    {
        reset(op.m_ptr);
        op.m_ptr = NULL;
        return *this;
    }

    /// Truth value operator.
    ///
    /// \return True if pointer is not empty.
    constexpr operator bool() const noexcept
    {
        return (m_ptr != NULL);
    }
};

}

#endif
