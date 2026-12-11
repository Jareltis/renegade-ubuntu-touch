/*
**	Command & Conquer Renegade(tm)
**	Copyright 2026 The Renegade Ubuntu Touch port contributors
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// ubuntu-touch: a client of the Maliit input method server for the game's text fields, see
// screenkeyboard.h.

#include "screenkeyboard.h"

#include "dialogcontrol.h"
#include "dialogmgr.h"
#include "editctrl.h"
#include "render2d.h"
#include "touchcontrols.h"
#include "win.h"
#include "ww3d2/presentrotation.h"

#include <SDL3/SDL.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#if defined(__linux__)

#include <dlfcn.h>
#include <sys/stat.h>

namespace
{
	// ------------------------------------------------------------------------------------------------
	// libdbus, loaded at run time: the library is on every system that has a Maliit server, and the
	// game must start without it.
	// ------------------------------------------------------------------------------------------------
	struct DBusConnection;
	struct DBusMessage;
	struct DBusErrorStorage { const char *name; const char *message; unsigned int flags; void *padding; };
	struct DBusIter { void *storage[16]; };	// DBusMessageIter (72 bytes on a 64-bit system), opaque here

	const int kMessageMethodCall = 1;

	struct DBusApi
	{
		void (*error_init)(DBusErrorStorage *);
		void (*error_free)(DBusErrorStorage *);
		DBusConnection *(*connection_open_private)(const char *, DBusErrorStorage *);
		void (*connection_set_exit_on_disconnect)(DBusConnection *, unsigned int);
		unsigned int (*connection_read_write)(DBusConnection *, int);
		DBusMessage *(*connection_pop_message)(DBusConnection *);
		unsigned int (*connection_send)(DBusConnection *, DBusMessage *, unsigned int *);
		void (*connection_flush)(DBusConnection *);
		unsigned int (*connection_get_is_connected)(DBusConnection *);
		void (*connection_close)(DBusConnection *);
		void (*connection_unref)(DBusConnection *);
		DBusMessage *(*message_new_method_call)(const char *, const char *, const char *, const char *);
		DBusMessage *(*message_new_method_return)(DBusMessage *);
		void (*message_unref)(DBusMessage *);
		int (*message_get_type)(DBusMessage *);
		const char *(*message_get_member)(DBusMessage *);
		unsigned int (*message_get_no_reply)(DBusMessage *);
		void (*message_set_no_reply)(DBusMessage *, unsigned int);
		unsigned int (*message_iter_init)(DBusMessage *, DBusIter *);
		int (*message_iter_get_arg_type)(DBusIter *);
		void (*message_iter_get_basic)(DBusIter *, void *);
		unsigned int (*message_iter_next)(DBusIter *);
		void (*message_iter_init_append)(DBusMessage *, DBusIter *);
		unsigned int (*message_iter_append_basic)(DBusIter *, int, const void *);
		unsigned int (*message_iter_open_container)(DBusIter *, int, const char *, DBusIter *);
		unsigned int (*message_iter_close_container)(DBusIter *, DBusIter *);
	};

	DBusApi s_dbus;

	bool Load_DBus()
	{
		void *lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
		if (lib == nullptr) {
			return false;
		}
		struct Symbol { void **slot; const char *name; };
		const Symbol symbols[] = {
			{ reinterpret_cast<void **>(&s_dbus.error_init), "dbus_error_init" },
			{ reinterpret_cast<void **>(&s_dbus.error_free), "dbus_error_free" },
			{ reinterpret_cast<void **>(&s_dbus.connection_open_private), "dbus_connection_open_private" },
			{ reinterpret_cast<void **>(&s_dbus.connection_set_exit_on_disconnect), "dbus_connection_set_exit_on_disconnect" },
			{ reinterpret_cast<void **>(&s_dbus.connection_read_write), "dbus_connection_read_write" },
			{ reinterpret_cast<void **>(&s_dbus.connection_pop_message), "dbus_connection_pop_message" },
			{ reinterpret_cast<void **>(&s_dbus.connection_send), "dbus_connection_send" },
			{ reinterpret_cast<void **>(&s_dbus.connection_flush), "dbus_connection_flush" },
			{ reinterpret_cast<void **>(&s_dbus.connection_get_is_connected), "dbus_connection_get_is_connected" },
			{ reinterpret_cast<void **>(&s_dbus.connection_close), "dbus_connection_close" },
			{ reinterpret_cast<void **>(&s_dbus.connection_unref), "dbus_connection_unref" },
			{ reinterpret_cast<void **>(&s_dbus.message_new_method_call), "dbus_message_new_method_call" },
			{ reinterpret_cast<void **>(&s_dbus.message_new_method_return), "dbus_message_new_method_return" },
			{ reinterpret_cast<void **>(&s_dbus.message_unref), "dbus_message_unref" },
			{ reinterpret_cast<void **>(&s_dbus.message_get_type), "dbus_message_get_type" },
			{ reinterpret_cast<void **>(&s_dbus.message_get_member), "dbus_message_get_member" },
			{ reinterpret_cast<void **>(&s_dbus.message_get_no_reply), "dbus_message_get_no_reply" },
			{ reinterpret_cast<void **>(&s_dbus.message_set_no_reply), "dbus_message_set_no_reply" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_init), "dbus_message_iter_init" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_get_arg_type), "dbus_message_iter_get_arg_type" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_get_basic), "dbus_message_iter_get_basic" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_next), "dbus_message_iter_next" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_init_append), "dbus_message_iter_init_append" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_append_basic), "dbus_message_iter_append_basic" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_open_container), "dbus_message_iter_open_container" },
			{ reinterpret_cast<void **>(&s_dbus.message_iter_close_container), "dbus_message_iter_close_container" },
		};
		for (const Symbol &symbol : symbols) {
			*symbol.slot = dlsym(lib, symbol.name);
			if (*symbol.slot == nullptr) {
				return false;
			}
		}
		return true;
	}

	// ------------------------------------------------------------------------------------------------
	// The Maliit protocol: the server object lives on the server's side of the private connection,
	// the input context object is ours and the server calls it.
	// ------------------------------------------------------------------------------------------------
	const char *const kServerPath = "/com/meego/inputmethod/uiserver1";
	const char *const kServerInterface = "com.meego.inputmethod.uiserver1";

	// Qt values the server uses in its key events.
	const int kQtKeyPress = 6;
	const int kQtKeyBackspace = 0x01000003;
	const int kQtKeyReturn = 0x01000004;
	const int kQtKeyEnter = 0x01000005;

	const Uint64 kRetryConnectMs = 5000;	// after a failed or lost connection
	const int kWantedFrames = 45;			// how long a tap on a field waits for the field to take the focus
	const int kChatWantedFrames = 90;		// how long a chat request waits for the chat line to open
	const Uint64 kAreaStaleMs = 1500;		// the server did not report the keyboard gone after we sent it away

	struct State
	{
		bool decided = false;			// availability was checked
		bool available = false;			// touch build, not switched off, libdbus and a server socket are there
		bool debug = false;
		std::string address;

		DBusConnection *connection = nullptr;
		Uint64 retryAt = 0;
		bool active = false;			// the server has our input context as the active one

		bool shown = false;				// we asked for the keyboard and nothing took it away since
		DialogControlClass *entry = nullptr;	// the field it types into; only ever compared with the focus
		int preeditChars = 0;			// characters at the end of the field that are the server's pre-edit text

		DialogControlClass *wanted = nullptr;	// a field that was tapped and has yet to take the focus
		int wantedFrames = 0;
		bool wantNextField = false;		// any field that takes the focus soon (the chat line)
		int wantNextFrames = 0;

		int coveredPixels = 0;			// height the keyboard covers at the bottom of the window (window pixels)
		Uint64 hiddenAt = 0;			// when we sent the keyboard away (0 while shown)
		float fieldBottom = 0.0f;		// bottom edge of the field in game pixels, for the picture shift
		bool everFocused = false;		// the window has reported the input focus at least once
	};

	State s_state;

	void Trace(const char *format, ...)
	{
		if (!s_state.debug) {
			return;
		}
		va_list args;
		va_start(args, format);
		std::fprintf(stderr, "[ggc] keyboard: ");
		std::vfprintf(stderr, format, args);
		std::fprintf(stderr, "\n");
		va_end(args);
	}

	bool Decide()
	{
		State &state = s_state;
		if (state.decided) {
			return state.available;
		}
		state.decided = true;
		const char *debug = std::getenv("GGC_SCREEN_KEYBOARD_DEBUG");
		state.debug = (debug != nullptr && debug[0] != '\0' && debug[0] != '0');
		const char *enabled = std::getenv("GGC_SCREEN_KEYBOARD");
		if (enabled != nullptr && enabled[0] == '0') {
			return false;
		}
		if (!TouchControls::Is_Enabled()) {
			return false;	// with a mouse there is a real keyboard
		}
		const char *address = std::getenv("MALIIT_SERVER_ADDRESS");
		if (address != nullptr && address[0] != '\0') {
			state.address = address;
		} else {
			const char *runtime_dir = std::getenv("XDG_RUNTIME_DIR");
			if (runtime_dir == nullptr || runtime_dir[0] == '\0') {
				return false;
			}
			const std::string socket_path = std::string(runtime_dir) + "/maliit-server";
			struct stat info;
			if (stat(socket_path.c_str(), &info) != 0 || !S_ISSOCK(info.st_mode)) {
				return false;	// no Maliit here
			}
			state.address = "unix:path=" + socket_path;
		}
		if (!Load_DBus()) {
			std::fprintf(stderr, "[ggc] keyboard: libdbus-1.so.3 is not usable, no on-screen keyboard\n");
			return false;
		}
		state.available = true;
		std::fprintf(stderr, "[ggc] keyboard: on-screen keyboard through the input method server at %s\n", state.address.c_str());
		return true;
	}

	void Disconnect(const char *why)
	{
		State &state = s_state;
		if (state.connection != nullptr) {
			s_dbus.connection_close(state.connection);
			s_dbus.connection_unref(state.connection);
			state.connection = nullptr;
			std::fprintf(stderr, "[ggc] keyboard: connection to the input method server closed (%s)\n", why);
		}
		state.active = false;
		state.shown = false;
		state.entry = nullptr;
		state.preeditChars = 0;
		state.coveredPixels = 0;
		state.retryAt = SDL_GetTicks() + kRetryConnectMs;
	}

	bool Connect()
	{
		State &state = s_state;
		if (state.connection != nullptr) {
			return true;
		}
		if (SDL_GetTicks() < state.retryAt) {
			return false;
		}
		DBusErrorStorage error;
		s_dbus.error_init(&error);
		state.connection = s_dbus.connection_open_private(state.address.c_str(), &error);
		if (state.connection == nullptr) {
			std::fprintf(stderr, "[ggc] keyboard: cannot reach the input method server: %s\n",
				error.message != nullptr ? error.message : "unknown error");
			s_dbus.error_free(&error);
			state.retryAt = SDL_GetTicks() + kRetryConnectMs;
			return false;
		}
		s_dbus.error_free(&error);
		s_dbus.connection_set_exit_on_disconnect(state.connection, 0);
		state.active = false;
		Trace("connected");
		return true;
	}

	// ---- calls to the server ---------------------------------------------------------------------

	void Send(DBusMessage *message)
	{
		if (message == nullptr || s_state.connection == nullptr) {
			return;
		}
		s_dbus.message_set_no_reply(message, 1);
		s_dbus.connection_send(s_state.connection, message, nullptr);
		s_dbus.message_unref(message);
	}

	void Call(const char *method)
	{
		if (s_state.connection == nullptr) {
			return;
		}
		Trace("-> %s", method);
		Send(s_dbus.message_new_method_call(nullptr, kServerPath, kServerInterface, method));
	}

	void Append_Entry(DBusIter *dict, const char *key, int type, const char *signature, const void *value)
	{
		DBusIter entry;
		DBusIter variant;
		s_dbus.message_iter_open_container(dict, 'e', nullptr, &entry);
		s_dbus.message_iter_append_basic(&entry, 's', &key);
		s_dbus.message_iter_open_container(&entry, 'v', signature, &variant);
		s_dbus.message_iter_append_basic(&variant, type, value);
		s_dbus.message_iter_close_container(&entry, &variant);
		s_dbus.message_iter_close_container(dict, &entry);
	}

	void Append_Bool(DBusIter *dict, const char *key, bool value)
	{
		const unsigned int raw = value ? 1u : 0u;
		Append_Entry(dict, key, 'b', "b", &raw);
	}

	void Append_Int(DBusIter *dict, const char *key, int value)
	{
		Append_Entry(dict, key, 'i', "i", &value);
	}

	void Append_String(DBusIter *dict, const char *key, const std::string &value)
	{
		const char *raw = value.c_str();
		Append_Entry(dict, key, 's', "s", &raw);
	}

	void Append_Utf8(std::string &out, unsigned int codepoint)
	{
		if (codepoint < 0x80) {
			out += static_cast<char>(codepoint);
		} else if (codepoint < 0x800) {
			out += static_cast<char>(0xC0 | (codepoint >> 6));
			out += static_cast<char>(0x80 | (codepoint & 0x3F));
		} else if (codepoint < 0x10000) {
			out += static_cast<char>(0xE0 | (codepoint >> 12));
			out += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (codepoint & 0x3F));
		} else {
			out += static_cast<char>(0xF0 | (codepoint >> 18));
			out += static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F));
			out += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (codepoint & 0x3F));
		}
	}

	// ---- the field ---------------------------------------------------------------------------------

	// A text field that takes typed text.
	DialogControlClass *Editable_Field(DialogControlClass *control)
	{
		if (control == nullptr || control->As_EditCtrlClass() == nullptr || !control->Is_Enabled()) {
			return nullptr;
		}
#ifdef ES_READONLY
		if ((control->Get_Style() & ES_READONLY) != 0) {
			return nullptr;
		}
#endif
		return control;
	}

	// The field that types, if it is still the one with the focus (then it is alive: a control that
	// is destroyed loses the focus first).
	DialogControlClass *Live_Field()
	{
		State &state = s_state;
		if (!state.shown || state.entry == nullptr) {
			return nullptr;
		}
		return (DialogMgrClass::Get_Focus() == state.entry) ? state.entry : nullptr;
	}

	int Field_Length(DialogControlClass *field)
	{
		EditCtrlClass *edit = (field != nullptr) ? field->As_EditCtrlClass() : nullptr;
		return (edit != nullptr) ? edit->Get_Text_Length() : 0;
	}

	// What the keyboard needs to know about the field: whether it has the focus, what kind of text it
	// takes, and the text around the cursor (which in these fields is at the end).
	void Send_Widget_Information(DialogControlClass *field, bool focused, bool focus_changed)
	{
		State &state = s_state;
		if (state.connection == nullptr) {
			return;
		}
		DBusMessage *message = s_dbus.message_new_method_call(nullptr, kServerPath, kServerInterface, "updateWidgetInformation");
		if (message == nullptr) {
			return;
		}
		DBusIter args;
		DBusIter dict;
		s_dbus.message_iter_init_append(message, &args);
		s_dbus.message_iter_open_container(&args, 'a', "{sv}", &dict);
		Append_Bool(&dict, "focusState", focused);
		if (focused && field != nullptr) {
			std::string text;
			int length = 0;
			const WCHAR *current = field->Get_Text();
			for (const WCHAR *c = current; c != nullptr && *c != 0; ++c) {
				Append_Utf8(text, static_cast<unsigned int>(*c));
				++length;
			}
			const uint32_t style = field->Get_Style();
			const bool secret = (style & ES_PASSWORD) != 0;
			const bool numeric = (style & ES_NUMBER) != 0;
			Append_Int(&dict, "contentType", numeric ? 1 : 0);	// free text / number
			Append_Bool(&dict, "hiddenText", secret);
			Append_Bool(&dict, "correctionEnabled", false);
			Append_Bool(&dict, "predictionEnabled", false);
			Append_Bool(&dict, "autocapitalizationEnabled", false);
			Append_String(&dict, "surroundingText", secret ? std::string() : text);
			Append_Int(&dict, "cursorPosition", secret ? 0 : length);
			Append_Int(&dict, "anchorPosition", secret ? 0 : length);
			Append_Bool(&dict, "hasSelection", false);
		}
		s_dbus.message_iter_close_container(&args, &dict);
		const unsigned int changed = focus_changed ? 1u : 0u;
		s_dbus.message_iter_append_basic(&args, 'b', &changed);
		Trace("-> updateWidgetInformation focus=%d changed=%d", focused ? 1 : 0, focus_changed ? 1 : 0);
		Send(message);
	}

	void Hide(const char *why)
	{
		State &state = s_state;
		if (!state.shown) {
			return;
		}
		std::fprintf(stderr, "[ggc] keyboard: hide (%s)\n", why);
		Call("hideInputMethod");
		Send_Widget_Information(nullptr, false, true);
		if (state.connection != nullptr) {
			s_dbus.connection_flush(state.connection);
		}
		state.shown = false;
		state.entry = nullptr;
		state.preeditChars = 0;
		state.hiddenAt = SDL_GetTicks();
	}

	void Show(DialogControlClass *field)
	{
		State &state = s_state;
		if (!Connect()) {
			return;
		}
		if (!state.active) {
			Call("activateContext");
			state.active = true;
		}
		state.shown = true;
		state.entry = field;
		state.preeditChars = 0;
		state.hiddenAt = 0;
		state.fieldBottom = field->Get_Window_Rect().Bottom;
		Send_Widget_Information(field, true, true);
		Call("showInputMethod");
		s_dbus.connection_flush(state.connection);
		std::fprintf(stderr, "[ggc] keyboard: show\n");
	}

	void Press_Key(uint32_t vkey)
	{
		DialogMgrClass::Inject_Key(vkey);
	}

	void Backspace(int count)
	{
		for (int i = 0; i < count && Live_Field() != nullptr; ++i) {
			Press_Key(VK_BACK);
		}
	}

	// Enter ends the edit. A chat line is taken out of the field (the dialog closes), a field that keeps
	// its text (a name) is done with.
	void Enter()
	{
		if (Live_Field() == nullptr) {
			return;
		}
		s_state.preeditChars = 0;
		Press_Key(VK_RETURN);
		DialogControlClass *field = Live_Field();	// the dialog may have closed or moved the focus
		if (field == nullptr) {
			Hide("the field is gone after Enter");
		} else if (Field_Length(field) > 0) {
			Hide("Enter");
		}
	}

	// Type UTF-8 text into the field; returns how many characters the field took.
	int Type_Text(const std::string &text)
	{
		DialogControlClass *field = Live_Field();
		if (field == nullptr) {
			return 0;
		}
		const int before = Field_Length(field);
		const char *cursor = text.c_str();
		size_t remaining = text.size();
		while (remaining > 0) {
			const Uint32 codepoint = SDL_StepUTF8(&cursor, &remaining);
			if (codepoint == SDL_INVALID_UNICODE_CODEPOINT) {
				continue;
			}
			if (codepoint == '\n' || codepoint == '\r') {
				Enter();
				if (Live_Field() == nullptr) {
					return 0;
				}
				continue;
			}
			if (codepoint >= 32 && codepoint < 0x10000) {
				DialogMgrClass::Inject_Unicode_Char(static_cast<WCHAR>(codepoint));
			}
		}
		field = Live_Field();
		return (field != nullptr) ? Field_Length(field) - before : 0;
	}

	// Take the pre-edit text (the word the keyboard is still composing) out of the field again, and
	// what a commit asks to replace: text that ends at the cursor, the only place these fields edit.
	void Remove_Preedit(int replace_start, int replace_length)
	{
		if (Live_Field() == nullptr) {
			return;
		}
		Backspace(s_state.preeditChars);
		s_state.preeditChars = 0;
		if (replace_length > 0 && replace_start == -replace_length) {
			Backspace(replace_length);
		}
	}

	// ---- calls from the server ---------------------------------------------------------------------

	bool Read_String(DBusIter *it, std::string &out)
	{
		if (s_dbus.message_iter_get_arg_type(it) != 's') {
			return false;
		}
		const char *raw = nullptr;
		s_dbus.message_iter_get_basic(it, &raw);
		out = (raw != nullptr) ? raw : "";
		s_dbus.message_iter_next(it);
		return true;
	}

	bool Read_Int(DBusIter *it, int &out)
	{
		if (s_dbus.message_iter_get_arg_type(it) != 'i') {
			return false;
		}
		s_dbus.message_iter_get_basic(it, &out);
		s_dbus.message_iter_next(it);
		return true;
	}

	void Handle_Call(DBusMessage *message)
	{
		State &state = s_state;
		const char *member = s_dbus.message_get_member(message);
		if (member == nullptr) {
			return;
		}
		DBusIter it;
		const bool has_args = s_dbus.message_iter_init(message, &it) != 0;
		bool text_changed = false;

		if (std::strcmp(member, "updateInputMethodArea") == 0) {
			int x = 0, y = 0, width = 0, height = 0;
			if (has_args && Read_Int(&it, x) && Read_Int(&it, y) && Read_Int(&it, width) && Read_Int(&it, height)) {
				state.coveredPixels = (height > 0) ? height : 0;
				Trace("<- area %d,%d %dx%d", x, y, width, height);
			}
		} else if (std::strcmp(member, "commitString") == 0) {
			std::string text;
			int replace_start = 0, replace_length = 0, cursor_pos = 0;
			if (has_args && Read_String(&it, text)) {
				if (!(Read_Int(&it, replace_start) && Read_Int(&it, replace_length) && Read_Int(&it, cursor_pos))) {
					replace_start = replace_length = 0;
				}
				Trace("<- commit '%s' replace %d,%d", text.c_str(), replace_start, replace_length);
				Remove_Preedit(replace_start, replace_length);
				Type_Text(text);
				text_changed = true;
			}
		} else if (std::strcmp(member, "updatePreedit") == 0) {
			std::string text;
			if (has_args && Read_String(&it, text)) {
				int replace_start = 0, replace_length = 0, cursor_pos = 0;
				s_dbus.message_iter_next(&it);	// the format list
				if (!(Read_Int(&it, replace_start) && Read_Int(&it, replace_length) && Read_Int(&it, cursor_pos))) {
					replace_start = replace_length = 0;
				}
				Trace("<- preedit '%s' replace %d,%d", text.c_str(), replace_start, replace_length);
				Remove_Preedit(replace_start, replace_length);
				state.preeditChars = Type_Text(text);
			}
		} else if (std::strcmp(member, "keyEvent") == 0) {
			int type = 0, key = 0, modifiers = 0;
			std::string text;
			if (has_args && Read_Int(&it, type) && Read_Int(&it, key) && Read_Int(&it, modifiers)) {
				Read_String(&it, text);
				Trace("<- key type %d key 0x%x text '%s'", type, key, text.c_str());
				if (type == kQtKeyPress) {
					if (key == kQtKeyBackspace) {
						Backspace(1);
						if (state.preeditChars > 0) {
							--state.preeditChars;
						}
					} else if (key == kQtKeyReturn || key == kQtKeyEnter) {
						Enter();
					} else if (!text.empty()) {
						state.preeditChars = 0;
						Type_Text(text);
					}
					text_changed = true;
				}
			}
		} else if (std::strcmp(member, "imInitiatedHide") == 0) {
			// the player closed the keyboard: it comes back with the next tap on a field
			if (state.shown) {
				std::fprintf(stderr, "[ggc] keyboard: closed by the player\n");
			}
			state.shown = false;
			state.entry = nullptr;
			state.preeditChars = 0;
			state.hiddenAt = SDL_GetTicks();
		} else if (std::strcmp(member, "activationLostEvent") == 0) {
			Trace("<- activation lost");
			state.active = false;
			state.shown = false;
			state.entry = nullptr;
			state.preeditChars = 0;
			state.hiddenAt = SDL_GetTicks();
		} else {
			Trace("<- %s (ignored)", member);
		}

		if (!s_dbus.message_get_no_reply(message)) {
			DBusMessage *reply = s_dbus.message_new_method_return(message);
			if (reply != nullptr) {
				// the two questions the server may ask: no pre-edit rectangle, no selection
				if (std::strcmp(member, "preeditRectangle") == 0) {
					DBusIter args;
					const unsigned int valid = 0;
					const int zero = 0;
					s_dbus.message_iter_init_append(reply, &args);
					s_dbus.message_iter_append_basic(&args, 'b', &valid);
					for (int i = 0; i < 4; ++i) {
						s_dbus.message_iter_append_basic(&args, 'i', &zero);
					}
				} else if (std::strcmp(member, "selection") == 0) {
					DBusIter args;
					const unsigned int valid = 0;
					const char *empty = "";
					s_dbus.message_iter_init_append(reply, &args);
					s_dbus.message_iter_append_basic(&args, 'b', &valid);
					s_dbus.message_iter_append_basic(&args, 's', &empty);
				}
				s_dbus.connection_send(state.connection, reply, nullptr);
				s_dbus.message_unref(reply);
			}
		}

		if (text_changed) {
			DialogControlClass *field = Live_Field();
			if (field != nullptr) {
				Send_Widget_Information(field, true, false);
			}
		}
	}

	void Pump()
	{
		State &state = s_state;
		if (state.connection == nullptr) {
			return;
		}
		s_dbus.connection_read_write(state.connection, 0);
		for (;;) {
			DBusMessage *message = s_dbus.connection_pop_message(state.connection);
			if (message == nullptr) {
				break;
			}
			if (s_dbus.message_get_type(message) == kMessageMethodCall) {
				Handle_Call(message);
			}
			s_dbus.message_unref(message);
			if (state.connection == nullptr) {
				return;
			}
		}
		if (!s_dbus.connection_get_is_connected(state.connection)) {
			Disconnect("the server went away");
		}
	}

	// Move the picture up while the keyboard covers the field that is typed into.
	void Update_Picture_Shift()
	{
		State &state = s_state;
		float shift = 0.0f;
		SDL_Window *window = reinterpret_cast<SDL_Window *>(MainWindow);
		if (state.coveredPixels > 0 && window != nullptr) {
			int window_w = 0;
			int window_h = 0;
			SDL_GetWindowSize(window, &window_w, &window_h);
			const float logical_h = Render2DClass::Get_Screen_Resolution().Height();
			DialogControlClass *field = Live_Field();
			if (field != nullptr) {
				state.fieldBottom = field->Get_Window_Rect().Bottom;
			}
			// only with the picture upright in the window: a keyboard along the side of a rotated
			// picture cannot be made room for this way
			if (window_h > 0 && logical_h > 0.0f && GgcPresentRotation::GetFor(window_w, window_h) == 0 && state.fieldBottom > 0.0f) {
				const float covered = static_cast<float>(state.coveredPixels) * logical_h / static_cast<float>(window_h);
				const float margin = logical_h * 0.02f;
				shift = state.fieldBottom + margin - (logical_h - covered);
				if (shift > covered) {
					shift = covered;
				}
				if (shift < 0.0f) {
					shift = 0.0f;
				}
			}
		}
		GgcPresentRotation::SetShift(shift);
	}

	bool Window_In_Front()
	{
		State &state = s_state;
		SDL_Window *window = reinterpret_cast<SDL_Window *>(MainWindow);
		if (window == nullptr) {
			return true;
		}
		const bool focused = (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
		if (focused) {
			state.everFocused = true;
		}
		// systems that never report the focus are not held back
		return focused || !state.everFocused;
	}
}

void ScreenKeyboard::Update()
{
	State &state = s_state;
	if (!Decide()) {
		return;
	}
	Pump();

	DialogControlClass *focus = DialogMgrClass::Get_Focus();

	// a field that was tapped has taken the focus: bring the keyboard up, or hand it over when it is
	// already up for another field
	if (state.wanted != nullptr) {
		if (focus == state.wanted) {
			state.wanted = nullptr;
			if (Editable_Field(focus) != nullptr) {
				if (!state.shown) {
					Show(focus);
				} else if (focus != state.entry) {
					state.entry = focus;
					state.preeditChars = 0;
					Call("reset");
					Send_Widget_Information(focus, true, true);
				}
			}
		} else if (++state.wantedFrames > kWantedFrames) {
			state.wanted = nullptr;
		}
	}
	// the chat line: whatever text field takes the focus next
	if (state.wantNextField) {
		if (Editable_Field(focus) != nullptr) {
			state.wantNextField = false;
			if (!state.shown) {
				Show(focus);
			}
		} else if (++state.wantNextFrames > kChatWantedFrames) {
			state.wantNextField = false;
		}
	}

	if (state.shown) {
		if (focus != state.entry) {
			Hide("the field lost the focus");
		} else if (!Window_In_Front()) {
			Hide("the game is in the background");
		}
	}

	// the server reports the keyboard's area while it slides away; do not wait for that forever
	if (!state.shown && state.coveredPixels > 0 && state.hiddenAt != 0 && SDL_GetTicks() - state.hiddenAt > kAreaStaleMs) {
		state.coveredPixels = 0;
	}
	if (state.coveredPixels == 0 && !state.shown) {
		state.fieldBottom = 0.0f;
	}
	Update_Picture_Shift();
}

void ScreenKeyboard::On_Tap(float x, float y)
{
	State &state = s_state;
	if (!Decide() || DialogMgrClass::Get_Dialog_Count() == 0) {
		return;
	}
	DialogControlClass *field = Editable_Field(DialogMgrClass::Find_Control(Vector2(x, y)));
	if (field != nullptr) {
		if (state.shown && field == state.entry) {
			return;	// already typing into this one
		}
		state.wanted = field;
		state.wantedFrames = 0;
	} else {
		state.wanted = nullptr;
		Hide("tap outside the field");
	}
}

void ScreenKeyboard::Show_For_Next_Field()
{
	State &state = s_state;
	if (!Decide()) {
		return;
	}
	state.wantNextField = true;
	state.wantNextFrames = 0;
}

bool ScreenKeyboard::Is_Shown()
{
	return s_state.shown;
}

void ScreenKeyboard::Shutdown()
{
	State &state = s_state;
	if (state.connection != nullptr) {
		Hide("shutdown");
		Disconnect("shutdown");
	}
	GgcPresentRotation::SetShift(0.0f);
}

#else // !__linux__

void ScreenKeyboard::Update() {}
void ScreenKeyboard::On_Tap(float, float) {}
void ScreenKeyboard::Show_For_Next_Field() {}
bool ScreenKeyboard::Is_Shown() { return false; }
void ScreenKeyboard::Shutdown() {}

#endif
