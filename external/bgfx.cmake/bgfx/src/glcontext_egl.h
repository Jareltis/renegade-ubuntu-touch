/*
 * Copyright 2011-2026 Branimir Karadzic. All rights reserved.
 * License: https://github.com/bkaradzic/bgfx/blob/master/LICENSE
 */

#ifndef BGFX_GLCONTEXT_EGL_H_HEADER_GUARD
#define BGFX_GLCONTEXT_EGL_H_HEADER_GUARD

#if BGFX_USE_EGL

#if BGFX_USE_GL_DYNAMIC_LIB
#	define EGL_EGL_PROTOTYPES 0
#endif // BGFX_USE_GL_DYNAMIC_LIB

#include <EGL/egl.h>
#include <EGL/eglext.h>

struct wl_egl_window;

// EGL pulls X11 crap...
#if defined(None)
#	undef None
#endif // defined(None)

#if defined(Success)
#	undef Success
#endif // defined(Success)

#if defined(Status)
#	undef Status
#endif // defined(Status)

namespace bgfx { namespace gl
{
	struct SwapChainGL;
	struct GgcPresenter;

	struct GlContext
	{
		GlContext()
			: m_eglDll(NULL)
			, m_current(NULL)
			, m_context(NULL)
			, m_display(NULL)
			, m_surface(NULL)
#if BX_PLATFORM_LINUX
			, m_waylandEglDll(NULL)
			, m_eglWindow(NULL)
#endif
			, m_msaaContext(false)
			, m_ggcPresenter(NULL)
			, m_ggcPresenting(false)
			, m_ggcPresenterFailed(false)
			, m_ggcSwapInterval(-1)
		{
		}

		void create(const Resolution& _resolution);
		void destroy();
		void resize(const Resolution& _resolution);

		uint64_t getCaps() const;
		SwapChainGL* createSwapChain(void* _nwh, int32_t _width, int32_t _height);
		void destroySwapChain(SwapChainGL*  _swapChain);
		void swap(SwapChainGL* _swapChain = NULL);
		void makeCurrent(SwapChainGL* _swapChain = NULL);

		void import();

		bool isValid() const
		{
			return NULL != m_context;
		}

		void* m_eglDll;
		SwapChainGL* m_current;
		EGLConfig  m_config;
		EGLContext m_context;
		EGLDisplay m_display;
		EGLSurface m_surface;

#if BX_PLATFORM_LINUX
		void*  m_waylandEglDll;
		struct wl_egl_window *m_eglWindow;
#endif

		// true when MSAA is handled by the context instead of using MSAA FBO
		bool m_msaaContext;

		// ubuntu-touch: GGC_PRESENT_THREAD=1, the window is presented by a thread of its own
		// (glcontext_egl.cpp, GgcPresenter; renderer_gl.cpp, ggcEnsureProxies). It can be switched
		// off and on again between frames (ggcSwitchPresenter): the window surface then goes back to
		// this thread, and the present thread waits without it.
		bool ggcPresenting() const
		{
			return m_ggcPresenting;
		}

		bool ggcPresenterFailed() const
		{
			return m_ggcPresenterFailed;
		}

		void ggcStartPresenter();
		void ggcSwitchPresenter(bool _on);
		void ggcPresent(uint32_t _texture, void* _fence, uint32_t _slot);
		void ggcWaitSlotFree(uint32_t _slot);
		void ggcWaitIdle();

		GgcPresenter* m_ggcPresenter;
		bool m_ggcPresenting;       // the present thread holds the window surface
		bool m_ggcPresenterFailed;  // it could not be started here: do not try again
		int m_ggcSwapInterval;      // the swap interval last asked for (-1: none yet)
	};
} /* namespace gl */ } // namespace bgfx

#endif // BGFX_USE_EGL

#endif // BGFX_GLCONTEXT_EGL_H_HEADER_GUARD
