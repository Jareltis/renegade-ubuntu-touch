/*
 * Copyright 2011-2026 Branimir Karadzic. All rights reserved.
 * License: https://github.com/bkaradzic/bgfx/blob/master/LICENSE
 */

#include "bgfx_p.h"

#if (BGFX_CONFIG_RENDERER_OPENGLES || BGFX_CONFIG_RENDERER_OPENGL)
#	include "renderer_gl.h"

#	if BGFX_USE_EGL

#		include <condition_variable>
#		include <mutex>
#		include <thread>
#		include <stdio.h>
#		include <stdlib.h>

#		if BX_PLATFORM_RPI
#			include <X11/Xlib.h>
#			include <bcm_host.h>
#		endif // BX_PLATFORM_RPI

#define _EGL_CHECK(_check, _call)                                   \
	BX_MACRO_BLOCK_BEGIN                                            \
		EGLBoolean success = _call;                                 \
		_check(success, #_call "; EGL error 0x%x", eglGetError() ); \
	BX_MACRO_BLOCK_END

#if BGFX_CONFIG_DEBUG
#	define EGL_CHECK(_call) _EGL_CHECK(BX_ASSERT, _call)
#else
#	define EGL_CHECK(_call) _call
#endif // BGFX_CONFIG_DEBUG

namespace bgfx { namespace gl
{
#ifndef EGL_CONTEXT_FLAG_NO_ERROR_BIT_KHR
#	define EGL_CONTEXT_FLAG_NO_ERROR_BIT_KHR 0x00000008
#endif // EGL_CONTEXT_FLAG_NO_ERROR_BIT_KHR

#if BGFX_USE_GL_DYNAMIC_LIB

#define EGL_IMPORT                                                            \
	EGL_IMPORT_FUNC(PFNEGLBINDAPIPROC,              eglBindAPI);              \
	EGL_IMPORT_FUNC(PFNEGLCHOOSECONFIGPROC,         eglChooseConfig);         \
	EGL_IMPORT_FUNC(PFNEGLCREATECONTEXTPROC,        eglCreateContext);        \
	EGL_IMPORT_FUNC(PFNEGLCREATEPBUFFERSURFACEPROC, eglCreatePbufferSurface); \
	EGL_IMPORT_FUNC(PFNEGLCREATEWINDOWSURFACEPROC,  eglCreateWindowSurface);  \
	EGL_IMPORT_FUNC(PFNEGLDESTROYCONTEXTPROC,       eglDestroyContext);       \
	EGL_IMPORT_FUNC(PFNEGLDESTROYSURFACEPROC,       eglDestroySurface);       \
	EGL_IMPORT_FUNC(PFNEGLGETCURRENTCONTEXTPROC,    eglGetCurrentContext);    \
	EGL_IMPORT_FUNC(PFNEGLGETCURRENTSURFACEPROC,    eglGetCurrentSurface);    \
	EGL_IMPORT_FUNC(PFNEGLGETPLATFORMDISPLAYPROC,   eglGetPlatformDisplay);   \
	EGL_IMPORT_FUNC(PFNEGLGETDISPLAYPROC,           eglGetDisplay);           \
	EGL_IMPORT_FUNC(PFNEGLGETERRORPROC,             eglGetError);             \
	EGL_IMPORT_FUNC(PFNEGLGETPROCADDRESSPROC,       eglGetProcAddress);       \
	EGL_IMPORT_FUNC(PFNEGLINITIALIZEPROC,           eglInitialize);           \
	EGL_IMPORT_FUNC(PFNEGLMAKECURRENTPROC,          eglMakeCurrent);          \
	EGL_IMPORT_FUNC(PFNEGLRELEASETHREADPROC,        eglReleaseThread);        \
	EGL_IMPORT_FUNC(PFNEGLSWAPBUFFERSPROC,          eglSwapBuffers);          \
	EGL_IMPORT_FUNC(PFNEGLSWAPINTERVALPROC,         eglSwapInterval);         \
	EGL_IMPORT_FUNC(PFNEGLTERMINATEPROC,            eglTerminate);            \
	EGL_IMPORT_FUNC(PFNEGLQUERYSTRINGPROC,          eglQueryString);          \
	EGL_IMPORT_FUNC(PFNEGLGETCONFIGSPROC,           eglGetConfigs);           \
	EGL_IMPORT_FUNC(PFNEGLGETCONFIGATTRIBPROC,      eglGetConfigAttrib);      \
	EGL_IMPORT_FUNC(PFNEGLQUERYSURFACEPROC,         eglQuerySurface);         \

#define EGL_IMPORT_FUNC(_proto, _func) _proto _func
EGL_IMPORT
#undef EGL_IMPORT_FUNC

	void* eglOpen()
	{
	    void* handle = bx::dlopen(
#if BX_PLATFORM_LINUX
			"libEGL.so.1"
#else
			"libEGL." BX_DL_EXT
#endif // BX_PLATFORM_*
			);

		BGFX_FATAL(NULL != handle, Fatal::UnableToInitialize, "Failed to load libEGL dynamic library.");

#define EGL_IMPORT_FUNC(_proto, _func)         \
	_func = (_proto)bx::dlsym(handle, #_func); \
	BX_TRACE("%p " #_func, _func);             \
	BGFX_FATAL(NULL != _func, Fatal::UnableToInitialize, "Failed get " #_func ".")
EGL_IMPORT
#undef EGL_IMPORT_FUNC

		return handle;
	}

	void eglClose(void* _handle)
	{
		bx::dlclose(_handle);

#define EGL_IMPORT_FUNC(_proto, _func) _func = NULL
EGL_IMPORT
#undef EGL_IMPORT_FUNC
	}

#else

	void* eglOpen()
	{
		return NULL;
	}

	void eglClose(void* /*_handle*/)
	{
	}
#endif // BGFX_USE_GL_DYNAMIC_LIB

#if BX_PLATFORM_LINUX
#	define WL_EGL_IMPORT                                                                            \
		WL_EGL_FUNC(struct wl_egl_window *, wl_egl_window_create, (struct wl_surface *, int, int) ) \
		WL_EGL_FUNC(void, wl_egl_window_destroy, (struct wl_egl_window *))                          \
		WL_EGL_FUNC(void, wl_egl_window_resize, (struct wl_egl_window *, int, int, int, int))       \
		WL_EGL_FUNC(void, wl_egl_window_get_attached_size, (struct wl_egl_window *, int *, int *) ) \

#	define WL_EGL_FUNC(rt, fname, params)     \
		typedef rt(*PFNWLEGL_##fname) params; \
		PFNWLEGL_##fname fname;

WL_EGL_IMPORT

#	undef WL_EGL_FUNC

	void* waylandEglOpen()
	{
		void* handle = bx::dlopen("libwayland-egl.so.1");
		BGFX_FATAL(handle != NULL, Fatal::UnableToInitialize, "Could not dlopen() libwayland-egl.so.1");

#	define WL_EGL_FUNC(rt, fname, params) fname = (PFNWLEGL_##fname) bx::dlsym(handle, #fname);
		WL_EGL_IMPORT
#	undef WL_EGL_FUNC

		return handle;
	}

	void waylandEglClose(void* _handle)
	{
		bx::dlclose(_handle);

#	define WL_EGL_FUNC(rt, fname, params) fname = NULL;
		WL_EGL_IMPORT
#	undef WL_EGL_FUNC
	}
#endif // BX_PLATFORM_LINUX

#	define GL_IMPORT(_optional, _proto, _func, _import) _proto _func = NULL
#	include "glimports.h"

	static EGLint s_contextAttrs[16];

	// ---------------------------------------------------------------------------------------------
	// ubuntu-touch: GGC_PRESENT_THREAD=1 (a Wayland window): the window surface belongs to a thread of
	// its own, which copies each finished frame into it and swaps. On Ubuntu Touch, libhybris' Wayland
	// platform makes eglSwapBuffers wait until the GPU has finished all the work sent before it (a
	// fence in finishSwap), so with the swap on the render thread the CPU's work on the next frame
	// never overlapped the GPU's work on the last one, and a frame took the sum of both. The render
	// thread now draws the window's picture into one of two frame buffers (renderer_gl.cpp,
	// ggcEnsureProxies) and hands it over with a fence; only this thread waits in eglSwapBuffers.
	// It can be switched off and on between frames (GlContext::ggcSwitchPresenter, the game's
	// bgfx::ggcSetPresentThread): off, the thread lets go of the window surface and the render thread
	// presents as before; the thread itself stays, idle, for the next time.
	// ---------------------------------------------------------------------------------------------
	enum GgcPresenterCommand
	{
		GGC_PRESENTER_NONE = 0,
		GGC_PRESENTER_RELEASE,  // let go of the window surface (the render thread takes it)
		GGC_PRESENTER_TAKE,     // take the window surface again (the render thread has let go of it)
	};

	struct GgcPresenter
	{
		EGLDisplay display;
		EGLSurface surface;
		EGLContext context;
		struct wl_egl_window* eglWindow;
		std::thread thread;
		std::mutex mutex;
		std::condition_variable cv;
		bool started;
		bool failed;
		bool quit;
		bool active;            // this thread holds the window surface
		int command;            // GgcPresenterCommand, from the render thread
		bool commandDone;
		bool hasFrame;          // a frame waits to be presented
		uint32_t frameTexture;
		GLsync frameFence;
		uint32_t frameSlot;
		bool slotBusy[2];       // a frame buffer the render thread must not draw into yet
		bool resize;            // wl_egl_window_resize, on this thread before its next swap
		int resizeWidth;
		int resizeHeight;
		int swapInterval;       // eglSwapInterval for this thread's surface; -1: unchanged
		GLuint program;
		GLint frameLocation;
		bool shotRequested;     // ggcRequestWindowShot: the window's picture as it is sent to the shell
		char shotPath[256];
	};

	static GgcPresenter* s_ggcPresenter = NULL;

	// ubuntu-touch: the next presented frame as the window shows it, read back after the copy
	// (32-bit TGA); the live test feed's "winshot <path>" (ggcphone.cpp)
	bool ggcRequestWindowShot(const char* _path)
	{
		GgcPresenter* p = s_ggcPresenter;
		if (NULL == p)
		{
			return false;
		}
		std::lock_guard<std::mutex> lock(p->mutex);
		if (!p->active)
		{
			return false;   // switched off: the render thread presents
		}
		bx::strCopy(p->shotPath, sizeof(p->shotPath), _path);
		p->shotRequested = true;
		return true;
	}

	static void ggcWriteWindowShot(const char* _path, int _width, int _height)
	{
		if (_width <= 0 || _height <= 0)
		{
			return;
		}
		const size_t size = size_t(_width) * size_t(_height) * 4;
		uint8_t* pixels = (uint8_t*)malloc(size);
		if (NULL == pixels)
		{
			return;
		}
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadPixels(0, 0, _width, _height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		for (size_t ii = 0; ii < size; ii += 4)
		{
			const uint8_t red = pixels[ii];
			pixels[ii] = pixels[ii + 2];
			pixels[ii + 2] = red;
		}
		FILE* file = fopen(_path, "wb");
		if (NULL != file)
		{
			// uncompressed true colour, origin at the bottom left like glReadPixels' rows
			uint8_t header[18] = {};
			header[2] = 2;
			header[12] = uint8_t(_width & 0xff);
			header[13] = uint8_t(_width >> 8);
			header[14] = uint8_t(_height & 0xff);
			header[15] = uint8_t(_height >> 8);
			header[16] = 32;
			header[17] = 8;
			fwrite(header, 1, sizeof(header), file);
			fwrite(pixels, 1, size, file);
			fclose(file);
			fprintf(stderr, "[ggc] present thread: window shot %dx%d -> %s\n", _width, _height, _path);
		}
		free(pixels);
	}

	static GLuint ggcCompileShader(GLenum _type, const char* _source)
	{
		GLuint shader = glCreateShader(_type);
		glShaderSource(shader, 1, &_source, NULL);
		glCompileShader(shader);
		GLint compiled = 0;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
		if (0 == compiled)
		{
			char info[512] = {};
			glGetShaderInfoLog(shader, sizeof(info), NULL, info);
			fprintf(stderr, "[ggc] present thread: shader: %s\n", info);
			glDeleteShader(shader);
			return 0;
		}
		return shader;
	}

	static bool ggcCreateBlitProgram(GgcPresenter& _p)
	{
		static const char* vs =
			"#version 300 es\n"
			"out vec2 v_uv;\n"
			"void main()\n"
			"{\n"
			"	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
			"	v_uv = p;\n"
			"	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
			"}\n";
		static const char* fs =
			"#version 300 es\n"
			"precision mediump float;\n"
			"uniform sampler2D s_frame;\n"
			"in vec2 v_uv;\n"
			"out vec4 o_color;\n"
			"void main()\n"
			"{\n"
			"	o_color = vec4(texture(s_frame, v_uv).rgb, 1.0);\n"
			"}\n";
		const GLuint vertex = ggcCompileShader(GL_VERTEX_SHADER, vs);
		const GLuint fragment = ggcCompileShader(GL_FRAGMENT_SHADER, fs);
		if (0 == vertex || 0 == fragment)
		{
			return false;
		}
		_p.program = glCreateProgram();
		glAttachShader(_p.program, vertex);
		glAttachShader(_p.program, fragment);
		glLinkProgram(_p.program);
		glDeleteShader(vertex);
		glDeleteShader(fragment);
		GLint linked = 0;
		glGetProgramiv(_p.program, GL_LINK_STATUS, &linked);
		if (0 == linked)
		{
			fprintf(stderr, "[ggc] present thread: the copy program does not link\n");
			return false;
		}
		_p.frameLocation = glGetUniformLocation(_p.program, "s_frame");
		return true;
	}

	static void ggcPresentThreadMain(GgcPresenter* _p)
	{
		GgcPresenter& p = *_p;
		bool ok = EGL_FALSE != eglMakeCurrent(p.display, p.surface, p.surface, p.context);
		if (ok)
		{
			ok = ggcCreateBlitProgram(p);
		}
		{
			std::lock_guard<std::mutex> lock(p.mutex);
			p.started = true;
			p.failed = !ok;
			p.active = ok;
		}
		p.cv.notify_all();
		if (!ok)
		{
			eglMakeCurrent(p.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
			eglReleaseThread();
			return;
		}

		for (;;)
		{
			uint32_t texture = 0;
			GLsync fence = NULL;
			uint32_t slot = 0;
			bool resize = false;
			int width = 0;
			int height = 0;
			int interval = -1;
			int command = GGC_PRESENTER_NONE;
			{
				std::unique_lock<std::mutex> lock(p.mutex);
				p.cv.wait(lock, [&p] { return p.quit || p.hasFrame || GGC_PRESENTER_NONE != p.command; });
				command = p.command;
				if (GGC_PRESENTER_NONE == command && !p.hasFrame)
				{
					break;
				}
				resize = p.resize;
				width = p.resizeWidth;
				height = p.resizeHeight;
				p.resize = false;
				interval = p.swapInterval;
				p.swapInterval = -1;
				if (GGC_PRESENTER_NONE == command)
				{
					texture = p.frameTexture;
					fence = p.frameFence;
					slot = p.frameSlot;
					p.hasFrame = false;
				}
			}
			p.cv.notify_all();

			if (resize && NULL != p.eglWindow)
			{
				wl_egl_window_resize(p.eglWindow, width, height, 0, 0);
			}

			if (GGC_PRESENTER_NONE != command)
			{
				// switched off: the window surface goes to the render thread (this context stays, without
				// a surface, for the next time); switched on again: it comes back here
				bool active = false;
				if (GGC_PRESENTER_TAKE == command)
				{
					active = EGL_FALSE != eglMakeCurrent(p.display, p.surface, p.surface, p.context);
					if (active && interval >= 0)
					{
						eglSwapInterval(p.display, interval);
					}
				}
				else
				{
					eglMakeCurrent(p.display, EGL_NO_SURFACE, EGL_NO_SURFACE, p.context);
				}
				{
					std::lock_guard<std::mutex> lock(p.mutex);
					p.active = active;
					p.command = GGC_PRESENTER_NONE;
					p.commandDone = true;
				}
				p.cv.notify_all();
				continue;
			}
			if (interval >= 0)
			{
				eglSwapInterval(p.display, interval);
			}
			if (NULL != fence)
			{
				// the GPU waits for the render thread's frame (glWaitSync), not this thread: a frame
				// more per second on the phone; GGC_PRESENT_WAIT=cpu makes this thread wait instead
				static const bool gpuWait = NULL == getenv("GGC_PRESENT_WAIT") || 'c' != getenv("GGC_PRESENT_WAIT")[0];
				if (gpuWait)
				{
					glWaitSync(fence, 0, GL_TIMEOUT_IGNORED);
				}
				else
				{
					while (GL_TIMEOUT_EXPIRED == glClientWaitSync(fence, 0, UINT64_C(100000000) ) )
					{
					}
				}
				glDeleteSync(fence);
			}

			EGLint surfaceWidth = 0;
			EGLint surfaceHeight = 0;
			eglQuerySurface(p.display, p.surface, EGL_WIDTH, &surfaceWidth);
			eglQuerySurface(p.display, p.surface, EGL_HEIGHT, &surfaceHeight);
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			glViewport(0, 0, surfaceWidth, surfaceHeight);
			glDisable(GL_SCISSOR_TEST);
			glDisable(GL_BLEND);
			glDisable(GL_DEPTH_TEST);
			glDisable(GL_STENCIL_TEST);
			glDisable(GL_CULL_FACE);
			glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
			glUseProgram(p.program);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, texture);
			glUniform1i(p.frameLocation, 0);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			{
				char shotPath[256] = {};
				{
					std::lock_guard<std::mutex> lock(p.mutex);
					if (p.shotRequested)
					{
						bx::strCopy(shotPath, sizeof(shotPath), p.shotPath);
						p.shotRequested = false;
					}
				}
				if ('\0' != shotPath[0])
				{
					ggcWriteWindowShot(shotPath, surfaceWidth, surfaceHeight);
				}
			}
			eglSwapBuffers(p.display, p.surface);

			{
				std::lock_guard<std::mutex> lock(p.mutex);
				p.slotBusy[slot] = false;
			}
			p.cv.notify_all();
		}

		glDeleteProgram(p.program);
		eglMakeCurrent(p.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		eglReleaseThread();
	}

	// The present thread is started at the context's creation when GGC_PRESENT_THREAD=1, or later, between
	// frames, the first time the game switches it on (ggcSwitchPresenter). If it cannot be started here,
	// the render thread presents and no other attempt is made.
	void GlContext::ggcStartPresenter()
	{
		m_ggcPresenterFailed = true;
#	if BX_PLATFORM_LINUX
		const char* extensions = eglQueryString(m_display, EGL_EXTENSIONS);
		if (NULL == m_eglWindow)
		{
			fprintf(stderr, "[ggc] present thread: off (not a Wayland window)\n");
			return;
		}
		if (NULL == extensions || bx::findIdentifierMatch(extensions, "EGL_KHR_surfaceless_context").isEmpty() )
		{
			fprintf(stderr, "[ggc] present thread: off (no EGL_KHR_surfaceless_context)\n");
			return;
		}
		if (NULL == glFenceSync || NULL == glWaitSync || NULL == glDeleteSync)
		{
			fprintf(stderr, "[ggc] present thread: off (no fence syncs)\n");
			return;
		}
		EGLContext context = eglCreateContext(m_display, m_config, m_context, s_contextAttrs);
		if (EGL_NO_CONTEXT == context)
		{
			fprintf(stderr, "[ggc] present thread: off (shared context: EGL error 0x%x)\n", eglGetError() );
			return;
		}
		// from now on this thread draws without a surface; the window surface is the present thread's
		if (EGL_FALSE == eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, m_context) )
		{
			fprintf(stderr, "[ggc] present thread: off (surfaceless: EGL error 0x%x)\n", eglGetError() );
			eglDestroyContext(m_display, context);
			return;
		}
		GgcPresenter* p = new GgcPresenter();
		p->display = m_display;
		p->surface = m_surface;
		p->context = context;
		p->eglWindow = m_eglWindow;
		p->swapInterval = m_ggcSwapInterval;
		p->thread = std::thread(ggcPresentThreadMain, p);
		{
			std::unique_lock<std::mutex> lock(p->mutex);
			p->cv.wait(lock, [p] { return p->started; });
		}
		if (p->failed)
		{
			p->thread.join();
			eglDestroyContext(m_display, context);
			delete p;
			eglMakeCurrent(m_display, m_surface, m_surface, m_context);
			fprintf(stderr, "[ggc] present thread: off (it could not start)\n");
			return;
		}
		m_ggcPresenter = p;
		s_ggcPresenter = p;
		m_ggcPresenting = true;
		m_ggcPresenterFailed = false;
		fprintf(stderr, "[ggc] present thread: on\n");
#	endif // BX_PLATFORM_LINUX
	}

	// a command to the present thread, answered before this returns
	static void ggcPresenterCommand(GgcPresenter& _p, int _command, int _swapInterval)
	{
		{
			std::lock_guard<std::mutex> lock(_p.mutex);
			_p.command = _command;
			_p.commandDone = false;
			if (0 <= _swapInterval)
			{
				_p.swapInterval = _swapInterval;
			}
		}
		_p.cv.notify_all();
		std::unique_lock<std::mutex> lock(_p.mutex);
		_p.cv.wait(lock, [&_p] { return _p.commandDone; });
	}

	// Render thread, between frames (renderer_gl.cpp, ggcApplyPresentMode): the window surface goes to
	// the present thread (on) or comes back to this thread (off). The frame buffers that stand in for
	// the window are the renderer's business.
	void GlContext::ggcSwitchPresenter(bool _on)
	{
		if (_on == m_ggcPresenting || NULL == m_display)
		{
			return;
		}
		if (_on)
		{
			if (NULL == m_ggcPresenter)
			{
				if (!m_ggcPresenterFailed)
				{
					ggcStartPresenter();
				}
				return;
			}
			// this thread lets go of the window first: a surface is current in one thread at a time
			eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, m_context);
			ggcPresenterCommand(*m_ggcPresenter, GGC_PRESENTER_TAKE, m_ggcSwapInterval);
			bool active = false;
			{
				std::lock_guard<std::mutex> lock(m_ggcPresenter->mutex);
				active = m_ggcPresenter->active;
			}
			if (!active)
			{
				eglMakeCurrent(m_display, m_surface, m_surface, m_context);
				m_ggcPresenterFailed = true;
				fprintf(stderr, "[ggc] present thread: it could not take the window again; staying off\n");
				return;
			}
			m_ggcPresenting = true;
			fprintf(stderr, "[ggc] present thread: on again\n");
		}
		else
		{
			if (NULL == m_ggcPresenter)
			{
				return;
			}
			// the frames already handed over are presented first
			ggcWaitIdle();
			ggcPresenterCommand(*m_ggcPresenter, GGC_PRESENTER_RELEASE, -1);
			m_ggcPresenting = false;
			eglMakeCurrent(m_display, m_surface, m_surface, m_context);
			if (0 <= m_ggcSwapInterval)
			{
				eglSwapInterval(m_display, m_ggcSwapInterval);
			}
			fprintf(stderr, "[ggc] present thread: off (the render thread presents)\n");
		}
	}

	void GlContext::ggcPresent(uint32_t _texture, void* _fence, uint32_t _slot)
	{
		GgcPresenter& p = *m_ggcPresenter;
		{
			// one frame waits at a time: the render thread runs at most one frame ahead of the window
			std::unique_lock<std::mutex> lock(p.mutex);
			p.cv.wait(lock, [&p] { return !p.hasFrame; });
			p.frameTexture = _texture;
			p.frameFence = (GLsync)_fence;
			p.frameSlot = _slot;
			p.slotBusy[_slot] = true;
			p.hasFrame = true;
		}
		p.cv.notify_all();
	}

	void GlContext::ggcWaitSlotFree(uint32_t _slot)
	{
		GgcPresenter& p = *m_ggcPresenter;
		std::unique_lock<std::mutex> lock(p.mutex);
		p.cv.wait(lock, [&p, _slot] { return !p.slotBusy[_slot]; });
	}

	void GlContext::ggcWaitIdle()
	{
		GgcPresenter& p = *m_ggcPresenter;
		std::unique_lock<std::mutex> lock(p.mutex);
		p.cv.wait(lock, [&p] { return !p.hasFrame && !p.slotBusy[0] && !p.slotBusy[1]; });
	}

	struct SwapChainGL
	{
		SwapChainGL(EGLDisplay _display, EGLConfig _config, EGLContext _context, EGLNativeWindowType _nwh, int32_t _width, int32_t _height)
			: m_nwh(_nwh)
			, m_display(_display)
#	if BX_PLATFORM_LINUX
			, m_eglWindow(NULL)
#	endif
		{
			EGLSurface defaultSurface = eglGetCurrentSurface(EGL_DRAW);

			BX_UNUSED(_width, _height);

			if (EGLNativeWindowType(0) == _nwh)
			{
				m_surface = eglCreatePbufferSurface(m_display, _config, NULL);
			}
			else
			{
#	if BX_PLATFORM_LINUX
				if (g_platformData.type == NativeWindowHandleType::Wayland)
				{
					// A wl_surface needs to be first wrapped in a wl_egl_window
					// before it can be used to create the EGLSurface.
					m_eglWindow = wl_egl_window_create( (wl_surface*)_nwh, _width, _height);
					_nwh = (EGLNativeWindowType) m_eglWindow;
				}
#	endif
				m_surface = eglCreateWindowSurface(m_display, _config, _nwh, NULL);
			}

			BGFX_FATAL(m_surface != EGL_NO_SURFACE, Fatal::UnableToInitialize, "Failed to create surface.");

			m_context = eglCreateContext(m_display, _config, _context, s_contextAttrs);
			BX_ASSERT(NULL != m_context, "Create swap chain failed: %x", eglGetError() );

			makeCurrent();
			GL_CHECK(glClearColor(0.0f, 0.0f, 0.0f, 0.0f) );
			GL_CHECK(glClear(GL_COLOR_BUFFER_BIT) );
			swapBuffers();

			GL_CHECK(glClear(GL_COLOR_BUFFER_BIT) );
			swapBuffers();

			EGL_CHECK(eglMakeCurrent(m_display, defaultSurface, defaultSurface, _context) );
		}

		~SwapChainGL()
		{
			EGLSurface defaultSurface = eglGetCurrentSurface(EGL_DRAW);
			EGLContext defaultContext = eglGetCurrentContext();

			EGL_CHECK(eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT) );
			EGL_CHECK(eglDestroyContext(m_display, m_context) );
			EGL_CHECK(eglDestroySurface(m_display, m_surface) );
#	if BX_PLATFORM_LINUX
			if (m_eglWindow)
			{
				wl_egl_window_destroy(m_eglWindow);
			}
#	endif
			EGL_CHECK(eglMakeCurrent(m_display, defaultSurface, defaultSurface, defaultContext) );
		}

		void makeCurrent()
		{
			EGL_CHECK(eglMakeCurrent(m_display, m_surface, m_surface, m_context) );
		}

		void swapBuffers()
		{
			EGL_CHECK(eglSwapBuffers(m_display, m_surface) );
		}

		EGLNativeWindowType m_nwh;
		EGLContext m_context;
		EGLDisplay m_display;
		EGLSurface m_surface;
#	if BX_PLATFORM_LINUX
		wl_egl_window *m_eglWindow;
#	endif
	};

#	if BX_PLATFORM_RPI
	typedef uint32_t DISPMANX_ELEMENT_HANDLE_T;
	typedef struct {
		DISPMANX_ELEMENT_HANDLE_T element;
		int width;   /* This is necessary because dispmanx elements are not queriable. */
		int height;
		} EGL_DISPMANX_WINDOW_T;
	static EGL_DISPMANX_WINDOW_T s_dispmanWindow;
#	endif // BX_PLATFORM_RPI

	void GlContext::create(const Resolution& _resolution)
	{
#	if BX_PLATFORM_RPI
		bcm_host_init();
#	endif // BX_PLATFORM_RPI

		m_eglDll = eglOpen();

		if (NULL == g_platformData.context)
		{
#	if BX_PLATFORM_RPI
			g_platformData.ndt = EGL_DEFAULT_DISPLAY;
#	endif // BX_PLATFORM_RPI

			EGLNativeDisplayType ndt = (EGLNativeDisplayType)g_platformData.ndt;
			EGLNativeWindowType  nwh = (EGLNativeWindowType )g_platformData.nwh;

#	if BX_PLATFORM_WINDOWS
			if (NULL == g_platformData.ndt)
			{
				ndt = GetDC( (HWND)g_platformData.nwh);
			}
#	endif // BX_PLATFORM_WINDOWS

			m_display = eglGetDisplay(NULL == ndt ? EGL_DEFAULT_DISPLAY : ndt);
			BGFX_FATAL(m_display != EGL_NO_DISPLAY, Fatal::UnableToInitialize, "Failed to create display %p", m_display);

			EGLint major = 0;
			EGLint minor = 0;
			EGLBoolean success = eglInitialize(m_display, &major, &minor);
			BGFX_FATAL(success && major >= 1 && minor >= 3, Fatal::UnableToInitialize, "Failed to initialize %d.%d", major, minor);

			BX_TRACE("EGL info:");
			const char* clientApis = eglQueryString(m_display, EGL_CLIENT_APIS);
			BX_TRACE("   APIs: %s", clientApis); BX_UNUSED(clientApis);

			const char* vendor = eglQueryString(m_display, EGL_VENDOR);
			BX_TRACE(" Vendor: %s", vendor); BX_UNUSED(vendor);

			const char* version = eglQueryString(m_display, EGL_VERSION);
			BX_TRACE("Version: %s", version); BX_UNUSED(version);

			const char* extensions = eglQueryString(m_display, EGL_EXTENSIONS);
			BX_TRACE("Supported EGL extensions:");
			dumpExtensions(extensions);

			if (BX_ENABLED(BGFX_CONFIG_RENDERER_OPENGL) )
			{
				EGLBoolean ok = eglBindAPI(EGL_OPENGL_API);
				BGFX_FATAL(ok, Fatal::UnableToInitialize, "Could not set API! error: %d", eglGetError());
			}

			const bool hasEglAndroidRecordable = !bx::findIdentifierMatch(extensions, "EGL_ANDROID_recordable").isEmpty();

			const uint32_t glVersion = !!BGFX_CONFIG_RENDERER_OPENGL
				? BGFX_CONFIG_RENDERER_OPENGL
				: BGFX_CONFIG_RENDERER_OPENGLES
				;

			const uint32_t msaa = (_resolution.reset & BGFX_RESET_MSAA_MASK)>>BGFX_RESET_MSAA_SHIFT;
			uint32_t msaaSamples = 0 == msaa ? 0 : 1<<msaa;

			const bool headless = EGLNativeWindowType(0) == nwh;

			const bimg::ImageBlockInfo& colorBlockInfo       = bimg::getBlockInfo(bimg::TextureFormat::Enum(_resolution.formatColor) );
			const bimg::ImageBlockInfo& depthStecilBlockInfo = bimg::getBlockInfo(bimg::TextureFormat::Enum(_resolution.formatDepthStencil) );

			EGLint numConfigs = 0;
			EGLConfig configs[256];
			eglGetConfigs(m_display, configs, BX_COUNTOF(configs), &numConfigs);

			BX_TRACE("");
			BX_TRACE("Number of EGL configs %d:", numConfigs);
			BX_TRACE("\t  +---------------------------------------------------------------  Configuration number.");
			BX_TRACE("\t  |                                          Renderable type bits:");
			BX_TRACE("\t  |   +-----------------------------------------------------------   - EGL_OPENGL_BIT");
			BX_TRACE("\t  |   |+----------------------------------------------------------   - EGL_OPENGL_ES2_BIT");
			BX_TRACE("\t  |   ||+---------------------------------------------------------   - EGL_OPENGL_ES3_BIT_KHR");
			BX_TRACE("\t  |   |||                                       Surface type bits:");
			BX_TRACE("\t  |   |||    +----------------------------------------------------   - EGL_SWAP_BEHAVIOR_PRESERVED_BIT");
			BX_TRACE("\t  |   |||    |+---------------------------------------------------   - EGL_MULTISAMPLE_RESOLVE_BOX_BIT");
			BX_TRACE("\t  |   |||    ||+--------------------------------------------------   - EGL_PBUFFER_BIT");
			BX_TRACE("\t  |   |||    |||+-------------------------------------------------   - EGL_PIXMAP_BIT");
			BX_TRACE("\t  |   |||    ||||+------------------------------------------------   - EGL_WINDOW_BIT");
			BX_TRACE("\t  |   |||    |||||                                                ");
			BX_TRACE("\t  |   |||    |||||    +-------------------------------------------  R size.");
			BX_TRACE("\t  |   |||    |||||    |   +---------------------------------------  G size.");
			BX_TRACE("\t  |   |||    |||||    |   |   +-----------------------------------  B size.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   +-------------------------------  A size.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   +---------------------------  Depth size.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   +-----------------------  Stencil size.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |                       ");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |   +-------------------  Min swap interval.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |   |   +---------------  Max swap interval.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |   |   |   +-----------  Samples");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |   |   |   |   +-------  Sample buffers.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |   |   |   |   |       ");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |   |   |   |   |    +--  Config ID.");
			BX_TRACE("\t  |   |||    |||||    |   |   |   |   |   |   |   |   |   |    |  ");

			EGLint maxSamples = 0;

			for (EGLint ii = 0; ii < numConfigs; ++ii)
			{
				char buffer[1024];
				bx::StaticMemoryBlockWriter smbw(buffer, sizeof(buffer)-1);

				int32_t total = 0;

				total += bx::write(&smbw, bx::ErrorAssert{}, "%3d: ", ii);

				EGLint renderableTypeBits;
				eglGetConfigAttrib(m_display, configs[ii], EGL_RENDERABLE_TYPE, &renderableTypeBits);

				total += bx::write(&smbw, bx::ErrorAssert{}, "[%c%c%c]"
					, renderableTypeBits & EGL_OPENGL_BIT         ? 'x' : ' '
					, renderableTypeBits & EGL_OPENGL_ES2_BIT     ? 'x' : ' '
					, renderableTypeBits & EGL_OPENGL_ES3_BIT_KHR ? 'x' : ' '
					);

				EGLint surfaceTypeBits;
				eglGetConfigAttrib(m_display, configs[ii], EGL_SURFACE_TYPE, &surfaceTypeBits);

				total += bx::write(&smbw, bx::ErrorAssert{}, ", [%c%c%c%c%c]"
					, surfaceTypeBits & EGL_MULTISAMPLE_RESOLVE_BOX_BIT ? 'x' : ' '
					, surfaceTypeBits & EGL_PBUFFER_BIT                 ? 'x' : ' '
					, surfaceTypeBits & EGL_PIXMAP_BIT                  ? 'x' : ' '
					, surfaceTypeBits & EGL_SWAP_BEHAVIOR_PRESERVED_BIT ? 'x' : ' '
					, surfaceTypeBits & EGL_WINDOW_BIT                  ? 'x' : ' '
					);

				EGLint samples;
				eglGetConfigAttrib(m_display, configs[ii], EGL_SAMPLES, &samples);
				maxSamples = bx::max(maxSamples, samples);

#define GET_CONFIG_ATTRIB(_attrib, _format) \
	{ \
		EGLint attribValue; \
		eglGetConfigAttrib(m_display, configs[ii], _attrib, &attribValue); \
		total += bx::write(&smbw, bx::ErrorAssert{}, _format, attribValue); \
	}

				GET_CONFIG_ATTRIB(EGL_RED_SIZE,          ", %2d");
				GET_CONFIG_ATTRIB(EGL_GREEN_SIZE,        ", %2d");
				GET_CONFIG_ATTRIB(EGL_BLUE_SIZE,         ", %2d");
				GET_CONFIG_ATTRIB(EGL_ALPHA_SIZE,        ", %2d");
				GET_CONFIG_ATTRIB(EGL_DEPTH_SIZE,        ", %2d");
				GET_CONFIG_ATTRIB(EGL_STENCIL_SIZE,      ", %2d");

				GET_CONFIG_ATTRIB(EGL_MIN_SWAP_INTERVAL, ", %2d");
				GET_CONFIG_ATTRIB(EGL_MAX_SWAP_INTERVAL, ", %2d");
				GET_CONFIG_ATTRIB(EGL_SAMPLES,           ", %2d");
				GET_CONFIG_ATTRIB(EGL_SAMPLE_BUFFERS,    ", %2d");

				GET_CONFIG_ATTRIB(EGL_CONFIG_ID,         ", %3d");

#undef GET_CONFIG_ATTRIB

				buffer[total] = '\0';

				BX_TRACE("\t%s", buffer);
			}

			for (uint32_t retry = 0; retry < 2; ++retry)
			{
				EGLint attrs[16*2 + 1];
				uint32_t numAttrs = 0;

				attrs[numAttrs++] = EGL_RENDERABLE_TYPE;
				attrs[numAttrs++] = !!BGFX_CONFIG_RENDERER_OPENGL
					? EGL_OPENGL_BIT
					: (glVersion >= 30) ? EGL_OPENGL_ES3_BIT_KHR : EGL_OPENGL_ES2_BIT
					;

				attrs[numAttrs++] = EGL_SURFACE_TYPE;
				attrs[numAttrs++] = headless ? EGL_PBUFFER_BIT : EGL_WINDOW_BIT;

				attrs[numAttrs++] = EGL_BLUE_SIZE;
				attrs[numAttrs++] = colorBlockInfo.bBits;

				attrs[numAttrs++] = EGL_GREEN_SIZE;
				attrs[numAttrs++] = colorBlockInfo.gBits;

				attrs[numAttrs++] = EGL_RED_SIZE;
				attrs[numAttrs++] = colorBlockInfo.rBits;

				attrs[numAttrs++] = EGL_ALPHA_SIZE;
				attrs[numAttrs++] = colorBlockInfo.aBits;

				attrs[numAttrs++] = EGL_DEPTH_SIZE;
				attrs[numAttrs++] = depthStecilBlockInfo.depthBits;

				attrs[numAttrs++] = EGL_STENCIL_SIZE;
				attrs[numAttrs++] = depthStecilBlockInfo.stencilBits;

				attrs[numAttrs++] = EGL_SAMPLES;
				attrs[numAttrs++] = (EGLint)bx::min(msaaSamples, maxSamples);

				if (hasEglAndroidRecordable)
				{
					attrs[numAttrs++] = EGL_RECORDABLE_ANDROID;
					attrs[numAttrs++] = 1;
				}

				attrs[numAttrs++] = EGL_NONE;

				BX_ASSERT(numAttrs < BX_COUNTOF(attrs), "Out-of-bounds (numAttrs %d, max %d)."
					, numAttrs
					, BX_COUNTOF(attrs)
					);

				success = eglChooseConfig(m_display, attrs, &m_config, 1, &numConfigs);

				if (!success
				||  0 == numConfigs)
				{
					msaaSamples = 0;
					continue;
				}

				break;
			}

			BGFX_FATAL(0 != numConfigs, Fatal::UnableToInitialize, "eglChooseConfig");

			m_msaaContext = 1 < msaaSamples;

#	if BX_PLATFORM_ANDROID
			EGLint format;
			eglGetConfigAttrib(m_display, m_config, EGL_NATIVE_VISUAL_ID, &format);
			ANativeWindow_setBuffersGeometry(
				  (ANativeWindow*)g_platformData.nwh
				, _resolution.width
				, _resolution.height
				, format
				);

#	elif BX_PLATFORM_RPI
			DISPMANX_DISPLAY_HANDLE_T dispmanDisplay = vc_dispmanx_display_open(0);
			DISPMANX_UPDATE_HANDLE_T  dispmanUpdate  = vc_dispmanx_update_start(0);

			VC_RECT_T dstRect = { 0, 0, int32_t(_resolution.width),        int32_t(_resolution.height)       };
			VC_RECT_T srcRect = { 0, 0, int32_t(_resolution.width)  << 16, int32_t(_resolution.height) << 16 };

			DISPMANX_ELEMENT_HANDLE_T dispmanElement = vc_dispmanx_element_add(dispmanUpdate
				, dispmanDisplay
				, 0
				, &dstRect
				, 0
				, &srcRect
				, DISPMANX_PROTECTION_NONE
				, NULL
				, NULL
				, DISPMANX_NO_ROTATE
				);

			s_dispmanWindow.element = dispmanElement;
			s_dispmanWindow.width   = _resolution.width;
			s_dispmanWindow.height  = _resolution.height;
			nwh = (EGLNativeWindowType) &s_dispmanWindow;

			vc_dispmanx_update_submit_sync(dispmanUpdate);
#	endif // BX_PLATFORM_ANDROID

#	if BX_PLATFORM_LINUX
			if (g_platformData.type == NativeWindowHandleType::Wayland)
			{
				m_waylandEglDll = waylandEglOpen();
			}
#	endif // BX_PLATFORM_LINUX

			if (headless)
			{
				EGLint pbAttribs[] =
				{
					EGL_WIDTH,  EGLint(1),
					EGL_HEIGHT, EGLint(1),

					EGL_NONE
				};

				m_surface = eglCreatePbufferSurface(m_display, m_config, pbAttribs);
			}
			else
			{
#	if BX_PLATFORM_LINUX
				if (g_platformData.type == NativeWindowHandleType::Wayland)
				{
					// A wl_surface needs to be first wrapped in a wl_egl_window
					// before it can be used to create the EGLSurface.
					m_eglWindow = wl_egl_window_create(
						  (wl_surface*)nwh
						, _resolution.width
						, _resolution.height
						);
					nwh = (EGLNativeWindowType) m_eglWindow;
				}
#	endif // BX_PLATFORM_LINUX

				m_surface = eglCreateWindowSurface(m_display, m_config, nwh, NULL);
			}

			BGFX_FATAL(m_surface != EGL_NO_SURFACE, Fatal::UnableToInitialize, "Failed to create surface.");

			const bool hasEglKhrCreateContext = !bx::findIdentifierMatch(extensions, "EGL_KHR_create_context").isEmpty();
			const bool hasEglKhrNoError       = !bx::findIdentifierMatch(extensions, "EGL_KHR_create_context_no_error").isEmpty();

			for (uint32_t ii = 0; ii < 2; ++ii)
			{
				bx::StaticMemoryBlockWriter writer(s_contextAttrs, sizeof(s_contextAttrs) );

				EGLint flags = 0;

#	if BX_PLATFORM_RPI
				BX_UNUSED(hasEglKhrCreateContext, hasEglKhrNoError);
#	else
				if (hasEglKhrCreateContext)
				{
					if (BX_ENABLED(BGFX_CONFIG_RENDERER_OPENGL) )
					{
						bx::write(&writer, EGLint(EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR), bx::ErrorAssert{});
						bx::write(&writer, EGLint(EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR), bx::ErrorAssert{});
					}

					bx::write(&writer, EGLint(EGL_CONTEXT_MAJOR_VERSION_KHR), bx::ErrorAssert{});
					bx::write(&writer, EGLint(glVersion / 10), bx::ErrorAssert{});

					bx::write(&writer, EGLint(EGL_CONTEXT_MINOR_VERSION_KHR), bx::ErrorAssert{});
					bx::write(&writer, EGLint(glVersion % 10), bx::ErrorAssert{});

					flags |= BGFX_CONFIG_DEBUG && hasEglKhrNoError ? 0
						| EGL_CONTEXT_FLAG_NO_ERROR_BIT_KHR
						: 0
						;

					if (0 == ii)
					{
						flags |= BGFX_CONFIG_DEBUG ? 0
							| EGL_CONTEXT_OPENGL_DEBUG_BIT_KHR
//							| EGL_OPENGL_ES3_BIT_KHR
							: 0
							;

						bx::write(&writer, EGLint(EGL_CONTEXT_FLAGS_KHR), bx::ErrorAssert{} );
						bx::write(&writer, flags, bx::ErrorAssert{});
					}
				}
				else
#	endif // BX_PLATFORM_RPI
				{
					bx::write(&writer, EGLint(EGL_CONTEXT_CLIENT_VERSION), bx::ErrorAssert{} );
					bx::write(&writer, EGLint(glVersion / 10), bx::ErrorAssert{} );
				}

				bx::write(&writer, EGLint(EGL_NONE), bx::ErrorAssert{} );

				m_context = eglCreateContext(m_display, m_config, EGL_NO_CONTEXT, s_contextAttrs);
				if (NULL != m_context)
				{
					break;
				}

				BX_TRACE("Failed to create EGL context with EGL_CONTEXT_FLAGS_KHR (%08x). Retrying without it!", flags);
			}

			BGFX_FATAL(m_context != EGL_NO_CONTEXT, Fatal::UnableToInitialize, "Failed to create context.");

			success = eglMakeCurrent(m_display, m_surface, m_surface, m_context);
			BGFX_FATAL(success, Fatal::UnableToInitialize, "Failed to set context.");
			m_current = NULL;

			eglSwapInterval(m_display, 0);
			m_ggcSwapInterval = 0;
		}

		import();

		if (NULL != m_display && ggcPresentThreadWanted() )
		{
			ggcStartPresenter();
		}

		g_internalData.context = m_context;
	}

	void GlContext::destroy()
	{
		BX_TRACE("GLContext::destroy()");
		if (NULL != m_display)
		{
			if (NULL != m_ggcPresenter)
			{
				GgcPresenter* p = m_ggcPresenter;
				s_ggcPresenter = NULL;
				{
					std::lock_guard<std::mutex> lock(p->mutex);
					p->quit = true;
				}
				p->cv.notify_all();
				p->thread.join();
				eglDestroyContext(m_display, p->context);
				delete p;
				m_ggcPresenter = NULL;
				m_ggcPresenting = false;
			}
			EGL_CHECK(eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT) );
			EGL_CHECK(eglDestroyContext(m_display, m_context) );
			EGL_CHECK(eglDestroySurface(m_display, m_surface) );

#	if BX_PLATFORM_LINUX
			if (m_eglWindow)
			{
				wl_egl_window_destroy(m_eglWindow);
				waylandEglClose(m_waylandEglDll);
				m_waylandEglDll = NULL;
			}
#	endif

			EGL_CHECK(eglTerminate(m_display) );
			m_context = NULL;
		}

		EGL_CHECK(eglReleaseThread() );
		eglClose(m_eglDll);
		m_eglDll = NULL;

#	if BX_PLATFORM_RPI
		bcm_host_deinit();
#	endif // BX_PLATFORM_RPI
	}

	void GlContext::resize(const Resolution& _resolution)
	{
#	if BX_PLATFORM_ANDROID
		if (NULL != m_display)
		{
			EGLNativeWindowType nwh = (EGLNativeWindowType )g_platformData.nwh;
			eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
			eglDestroySurface(m_display, m_surface);

			m_surface = eglCreateWindowSurface(m_display, m_config, nwh, NULL);
			BGFX_FATAL(m_surface != EGL_NO_SURFACE, Fatal::UnableToInitialize, "Failed to create surface.");

			EGLBoolean success = eglMakeCurrent(m_display, m_surface, m_surface, m_context);
			BGFX_FATAL(success, Fatal::UnableToInitialize, "Failed to set context.");

			EGLint format;
			eglGetConfigAttrib(m_display, m_config, EGL_NATIVE_VISUAL_ID, &format);
			ANativeWindow_setBuffersGeometry(
				  (ANativeWindow*)g_platformData.nwh
				, _resolution.width
				, _resolution.height
				, format
				);
		}
#	elif BX_PLATFORM_EMSCRIPTEN
		EMSCRIPTEN_CHECK(emscripten_set_canvas_element_size(
			  HTML5_TARGET_CANVAS_SELECTOR
			, _resolution.width
			, _resolution.height
			)
			);
#	elif BX_PLATFORM_LINUX
		if (m_ggcPresenting)
		{
			// the window surface is the present thread's: it resizes the window before its next swap
			std::lock_guard<std::mutex> lock(m_ggcPresenter->mutex);
			m_ggcPresenter->resize = true;
			m_ggcPresenter->resizeWidth = int(_resolution.width);
			m_ggcPresenter->resizeHeight = int(_resolution.height);
		}
		else if (NULL != m_eglWindow)
		{
			wl_egl_window_resize(
				  m_eglWindow
				, _resolution.width
				, _resolution.height
				, 0
				, 0
				);
		}
#	endif // BX_PLATFORM_*

		if (NULL != m_display)
		{
			const bool vsync = !!(_resolution.reset & BGFX_RESET_VSYNC);
			m_ggcSwapInterval = vsync ? 1 : 0;
			if (m_ggcPresenting)
			{
				std::lock_guard<std::mutex> lock(m_ggcPresenter->mutex);
				m_ggcPresenter->swapInterval = vsync ? 1 : 0;
			}
			else
			{
				EGL_CHECK(eglSwapInterval(m_display, vsync ? 1 : 0) );
			}
		}
	}

	uint64_t GlContext::getCaps() const
	{
		return BX_ENABLED(0
			| BX_PLATFORM_LINUX
			| BX_PLATFORM_WINDOWS
			| BX_PLATFORM_ANDROID
			)
			? BGFX_CAPS_SWAP_CHAIN
			: 0
			;
	}

	SwapChainGL* GlContext::createSwapChain(void* _nwh, int32_t _width, int32_t _height)
	{
		return BX_NEW(g_allocator, SwapChainGL)(m_display, m_config, m_context, (EGLNativeWindowType)_nwh, _width, _height);
	}

	void GlContext::destroySwapChain(SwapChainGL* _swapChain)
	{
		bx::deleteObject(g_allocator, _swapChain);
	}

	void GlContext::swap(SwapChainGL* _swapChain)
	{
		makeCurrent(_swapChain);

		if (NULL == _swapChain)
		{
			if (NULL != m_display && !m_ggcPresenting)
			{
				EGL_CHECK(eglSwapBuffers(m_display, m_surface) );
			}
		}
		else
		{
			_swapChain->swapBuffers();
		}
	}

	void GlContext::makeCurrent(SwapChainGL* _swapChain)
	{
		if (m_current != _swapChain)
		{
			m_current = _swapChain;

			if (NULL == _swapChain)
			{
				if (NULL != m_display)
				{
					// with the present thread the window surface is that thread's
					const EGLSurface surface = m_ggcPresenting ? EGL_NO_SURFACE : m_surface;
					EGL_CHECK(eglMakeCurrent(m_display, surface, surface, m_context) );
				}
			}
			else
			{
				_swapChain->makeCurrent();
			}
		}
	}

	void GlContext::import()
	{
		BX_TRACE("Import:");

#	if BX_PLATFORM_WINDOWS || BX_PLATFORM_LINUX
#		if BX_PLATFORM_WINDOWS
#			if BGFX_CONFIG_RENDERER_OPENGL
#				define LIBRARY_NAME "libGL.dll"
#			else
#				define LIBRARY_NAME "libGLESv2.dll"
#			endif // BGFX_CONFIG_RENDERER_OPENGL
#		elif BX_PLATFORM_LINUX
#			if BGFX_CONFIG_RENDERER_OPENGL
#				define LIBRARY_NAME "libGL.so.1"
#			else
#				define LIBRARY_NAME "libGLESv2.so.2"
#			endif // BGFX_CONFIG_RENDERER_OPENGL
#		endif

		void* lib = bx::dlopen(LIBRARY_NAME);

#		define GL_EXTENSION(_optional, _proto, _func, _import)                           \
			{                                                                            \
				if (NULL == _func)                                                       \
				{                                                                        \
					_func = bx::dlsym<_proto>(lib, #_import);                            \
					BX_TRACE("\t%p " #_func " (" #_import ")", _func);                   \
					BGFX_FATAL(_optional || NULL != _func                                \
						, Fatal::UnableToInitialize                                      \
						, "Failed to create OpenGLES context. eglGetProcAddress(\"%s\")" \
						, #_import);                                                     \
				}                                                                        \
			}
#	else
#		define GL_EXTENSION(_optional, _proto, _func, _import)                           \
			{                                                                            \
				if (NULL == _func)                                                       \
				{                                                                        \
					_func = reinterpret_cast<_proto>(eglGetProcAddress(#_import) );      \
					BX_TRACE("\t%p " #_func " (" #_import ")", _func);                   \
					BGFX_FATAL(_optional || NULL != _func                                \
						, Fatal::UnableToInitialize                                      \
						, "Failed to create OpenGLES context. eglGetProcAddress(\"%s\")" \
						, #_import);                                                     \
				}                                                                        \
			}

#	endif // BX_PLATFORM_

#	include "glimports.h"

#	undef GL_EXTENSION
	}

} /* namespace gl */ } // namespace bgfx

#	endif // BGFX_USE_EGL
#endif // (BGFX_CONFIG_RENDERER_OPENGLES || BGFX_CONFIG_RENDERER_OPENGL)
