/*
**	Command & Conquer Renegade(tm)
**	Copyright 2025 Electronic Arts Inc.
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

/***********************************************************************************************
 ***                            Confidential - Westwood Studios                              ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Commando                                                     *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/Commando/init.cpp                            $*
 *                                                                                             *
 *                      $Author:: Steve_t                                                     $*
 *                                                                                             *
 *                     $Modtime:: 10/16/02 11:10a                                             $*
 *                                                                                             *
 *                    $Revision:: 258                                                         $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   Commando_Assert_Handler -- Commando callback function for WWASSERT's                      *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "init.h"
#include "debug.h"
#include "wwmath.h"
#include "ww3d.h"
#include "wwphys.h"
#include "WWAudio.h"
#include "wwsaveload.h"
#include "input.h"
#include "inputconfigmgr.h"
//#include "gamesettings.h"
#include "ffactory.h"
#include "assets.h"
#include "_globals.h"
#include "combatgmode.h"	// gamemode
#include "langmode.h"		// gamemode
#include "wolgmode.h"		// gamemode
#include "movie.h"			// gamemode
#include "gamemenu.h"		// gamemode
#include "overlay.h"			// gamemode
#include "multihud.h"		// gamemode
#include "console.h"			// gamemode
#include "textdisplay.h"	// gamemode
#include "scorescreen.h"	// gamemode
#include "msgloop.h"
#include "resource.h"
#include "miscutil.h"
#include "cnetwork.h"
#include "mathutil.h"
#include "win.h"
#include "part_ldr.h"
#include "savegame.h"
#include	"systemsettings.h"
#include "gamedata.h"
#include "sphereobj.h"
#include "ringobj.h"
#include "diagnostics.h"
#include "devoptions.h"
#include "translatedb.h"
#include "useroptions.h"
#include "pathmgr.h"
#include "string_ids.h"
#include "soundrobj.h"
#include "crandom.h"
#include "wwlib_debug.h"
#include "systimer.h"
#include "renegadedialogmgr.h"
#include "campaign.h"
#include "diaglog.h"
#include "mpsettingsmgr.h"
#include "mixfile.h"
#include "ffactorylist.h"
#include "gameinitmgr.h"
#include "serverfps.h"
#include "nicenum.h"
#include "encyclopediamgr.h"
#include "texturethumbnail.h"
#include "playermanager.h"
#include "teammanager.h"
#include "stackdump.h"
#include "registry.h"
#include "bandwidthgraph.h"
#include "buildnum.h"
#include "AutoStart.h"
#include "Except.h"
#include "wwmemlog.h"
#include "Except.h"
#include "ConsoleMode.h"
#include "ServerSettings.h"
#include "pscene.h"
#include "dazzle.h"
#include "skinpackagemgr.h"
#include "modpackagemgr.h"
#include "GameSpy_QnR.h"
#include "gamespyadmin.h"
#include "shutdown.h"
#include "specialbuilds.h"
#include "renegadecheatmgr.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

extern const char *VALUE_NAME_TEXTURE_FILTER_MODE;

/*
** Define IMMEDIATE_LOAD if you want to have the game start right
** up in a given level (for profiling for example)
*/

// HACK: ATI demo loads the demo level bypassing the mainmenu
#ifdef ATI_DEMO_HACK
#define IMMEDIATE_LOAD						1
#define IMMEDIATE_LOAD_LEVELNAME			"MDD_0807.mix"
#else
#define IMMEDIATE_LOAD						0
#define IMMEDIATE_LOAD_LEVELNAME			"MDD_0803.mix"
#endif




/*
** This defines the subdirectory where the game will load all data from
*/
const char *	DATA_SUBDIRECTORY			= "DATA\\";
const char *	SAVE_SUBDIRECTORY			= "DATA\\SAVE\\";
const char *	CONFIG_SUBDIRECTORY		= "DATA\\CONFIG\\";
const char *	MOVIES_SUBDIRECTORY		= "DATA\\MOVIES\\";

namespace
{
struct GameDataSearchCandidate
{
	const char *Label = NULL;
	std::string Path;
};

struct GameDataDirectories
{
	bool Found = false;
	std::string SourceLabel;
	std::string Root;
	std::string Data;
	std::string Save;
	std::string Config;
	std::string Movies;
	std::string RootMixPattern;
	std::string DataMixPattern;
};

char To_Lower_ASCII(char ch)
{
	return static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
}

bool Equals_Ignore_Case(std::string_view lhs, std::string_view rhs)
{
	if (lhs.size() != rhs.size()) {
		return false;
	}

	for (std::size_t index = 0; index < lhs.size(); ++index) {
		if (To_Lower_ASCII(lhs[index]) != To_Lower_ASCII(rhs[index])) {
			return false;
		}
	}

	return true;
}

std::string Ensure_Trailing_Path_Separator(std::string path)
{
	if (!path.empty() && !renegade_osdep::Is_Path_Separator(path[path.size() - 1])) {
		path += '/';
	}

	return path;
}

std::string Resolve_Existing_Or_Normalized_Path(const std::string &path)
{
	std::string resolved_path;
	if (renegade_osdep::Resolve_Existing_Path(path.c_str(), resolved_path)) {
		return renegade_osdep::Trim_Trailing_Path_Separators(resolved_path);
	}

	return renegade_osdep::Trim_Trailing_Path_Separators(renegade_osdep::Normalize_Path(path.c_str()));
}

std::string Current_Working_Directory_Path(void)
{
	char *current_directory = SDL_GetCurrentDirectory();
	if (current_directory == NULL || current_directory[0] == 0) {
		if (current_directory != NULL) {
			SDL_free(current_directory);
		}

		return Resolve_Existing_Or_Normalized_Path(".");
	}

	std::string path = Resolve_Existing_Or_Normalized_Path(current_directory);
	SDL_free(current_directory);
	return path;
}

std::string Executable_Directory_Path(void)
{
	char path[MAX_PATH] = { 0 };
	if (::GetModuleFileName(NULL, path, sizeof(path)) == 0 || path[0] == 0) {
		return std::string();
	}

	return Resolve_Existing_Or_Normalized_Path(renegade_osdep::Get_Parent_Path(path).c_str());
}

bool Has_Core_Data_Files(const std::string &root_path)
{
	const std::string data_path = renegade_osdep::Join_Path(root_path, "Data");
	return renegade_osdep::Path_Exists(renegade_osdep::Join_Path(data_path, "Always2.dat"))
		&& renegade_osdep::Path_Exists(renegade_osdep::Join_Path(data_path, "always.dbs"))
		&& renegade_osdep::Path_Exists(renegade_osdep::Join_Path(data_path, "always.dat"));
}

bool Has_Data_Directory(const std::string &root_path)
{
	return renegade_osdep::Path_Is_Directory(renegade_osdep::Join_Path(root_path, "Data"));
}

void Populate_Game_Data_Directories(const std::string &root_path, const char *source_label, GameDataDirectories &directories)
{
	const std::string resolved_root = Resolve_Existing_Or_Normalized_Path(root_path);
	const std::string resolved_data = Resolve_Existing_Or_Normalized_Path(renegade_osdep::Join_Path(resolved_root, "Data"));
	const std::string resolved_save = Resolve_Existing_Or_Normalized_Path(renegade_osdep::Join_Path(resolved_data, "save"));
	const std::string resolved_config = Resolve_Existing_Or_Normalized_Path(renegade_osdep::Join_Path(resolved_data, "config"));
	const std::string resolved_movies = Resolve_Existing_Or_Normalized_Path(renegade_osdep::Join_Path(resolved_data, "Movies"));

	directories.SourceLabel = (source_label != NULL) ? source_label : "";
	directories.Root = Ensure_Trailing_Path_Separator(resolved_root);
	directories.Data = Ensure_Trailing_Path_Separator(resolved_data);
	directories.Save = Ensure_Trailing_Path_Separator(resolved_save);
	directories.Config = Ensure_Trailing_Path_Separator(resolved_config);
	directories.Movies = Ensure_Trailing_Path_Separator(resolved_movies);
	directories.RootMixPattern = renegade_osdep::Join_Path(resolved_root, "*.mix");
	directories.DataMixPattern = renegade_osdep::Join_Path(resolved_data, "*.mix");
}

void Append_Search_Candidate(std::vector<GameDataSearchCandidate> &candidates, const char *label, const std::string &path)
{
	if (path.empty()) {
		return;
	}

	const std::string normalized_path = Resolve_Existing_Or_Normalized_Path(path);
	for (const GameDataSearchCandidate &candidate : candidates) {
		if (candidate.Path == normalized_path) {
			return;
		}
	}

	GameDataSearchCandidate candidate;
	candidate.Label = label;
	candidate.Path = normalized_path;
	candidates.push_back(candidate);
}

void Append_Root_Candidate(std::vector<std::string> &root_candidates, const std::string &path)
{
	if (path.empty()) {
		return;
	}

	const std::string normalized_path = Resolve_Existing_Or_Normalized_Path(path);
	for (const std::string &candidate : root_candidates) {
		if (candidate == normalized_path) {
			return;
		}
	}

	root_candidates.push_back(normalized_path);
}

GameDataDirectories Resolve_Game_Data_Directories(void)
{
	std::vector<GameDataSearchCandidate> candidates;
	if (const char *command_line_directory = cUserOptions::Get_Game_Data_Directory();
		command_line_directory != NULL && command_line_directory[0] != 0) {
		Append_Search_Candidate(candidates, "command-line switch", command_line_directory);
	}
	Append_Search_Candidate(candidates, "current working directory", Current_Working_Directory_Path());
	Append_Search_Candidate(candidates, "executable directory", Executable_Directory_Path());

	for (const GameDataSearchCandidate &candidate : candidates) {
		std::vector<std::string> root_candidates;
		Append_Root_Candidate(root_candidates, candidate.Path);
		if (Equals_Ignore_Case(renegade_osdep::Get_Filename_Part(candidate.Path), "Data")) {
			Append_Root_Candidate(root_candidates, renegade_osdep::Get_Parent_Path(candidate.Path));
		}

		for (const std::string &root_candidate : root_candidates) {
			if (!Has_Data_Directory(root_candidate) || !Has_Core_Data_Files(root_candidate)) {
				continue;
			}

			GameDataDirectories directories;
			directories.Found = true;
			Populate_Game_Data_Directories(root_candidate, candidate.Label, directories);
			renegade_osdep::Set_Compatibility_Path_Fallback_Root(directories.Root.c_str());
			std::printf("Game data root: %s (%s)\n", directories.Root.c_str(), directories.SourceLabel.c_str());
			return directories;
		}
	}

	GameDataDirectories fallback_directories;
	if (!candidates.empty()) {
		Populate_Game_Data_Directories(candidates.front().Path, candidates.front().Label, fallback_directories);
	} else {
		Populate_Game_Data_Directories(Current_Working_Directory_Path(), "current working directory", fallback_directories);
	}

	std::fprintf(stderr, "Game data root not found; searched in this order:\n");
	for (const GameDataSearchCandidate &candidate : candidates) {
		std::fprintf(stderr, "  %s: %s\n", candidate.Label, candidate.Path.c_str());
	}
	std::fprintf(stderr, "Falling back to: %s\n", fallback_directories.Root.c_str());
	renegade_osdep::Set_Compatibility_Path_Fallback_Root(fallback_directories.Root.c_str());
	return fallback_directories;
}

const GameDataDirectories &Get_Game_Data_Directories(void)
{
	static const GameDataDirectories directories = Resolve_Game_Data_Directories();
	return directories;
}
}


#define	STRINGS_FILENAME					"STRINGS.TDB"
#define	CONV_DB_FILENAME					"CONV10.CDB"

/*
** DebugDisplayHandler
*/
TextDebugDisplayHandlerClass				TextDisplayHandler;

/*
** Used to modify where game entries are kept in the registry.
*/
extern char DefaultRegistryModifier[1024];

/*
** Static global lod settings for particles
*/
static const float _ParticleLODScreenSizes[17] =
{
	0.0025f,
	0.0050f,
	0.0075f,
	0.0100f,
	0.0300f,
	0.0500f,
	0.0700f,
	0.0900f,
	0.1000f,
	0.3000f,
	0.5000f,
	1.0000f,
	1.2500f,
	1.5000f,
	1.7500f,
	2.0000f,
	NO_MAX_SCREEN_SIZE
};


/***********************************************************************************************
 * Append_To_Assert_History --  keeps a timestamped history of asserts.                        *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   9/26/2001  tss : Created.                                                                 *
 *=============================================================================================*/
void Append_To_Assert_History(const char * message)
{
	if (message == NULL) {
		//
		// bail
		//
		return;
	}

	SDL_IOStream * file = renegade_osdep::Open_C_File("_asserts.txt", "at");
   if (file == NULL) {
		return;
	}

	char line[2000] = "";

	//
	// Blank lines plus timestamp
	//
	::sprintf(line, "\n\nWhen:       %s\n", cMiscUtil::Get_Text_Time());
	renegade_osdep::Write_C_File(file, line, ::strlen(line));

	//
	// version #
	//
	::sprintf(line, "Version:    %d\n", DebugManager::Get_Version_Number());
	renegade_osdep::Write_C_File(file, line, ::strlen(line));

	//
	// Full filename
	//
	char full_filename[MAX_PATH];
	::GetModuleFileName(NULL, full_filename, sizeof(full_filename));
	::sprintf(line, "Filename:   %s\n", full_filename);
	renegade_osdep::Write_C_File(file, line, ::strlen(line));

	//
	// File size
	//
	HANDLE hfile = ::CreateFile(full_filename, 0, 0, NULL, OPEN_EXISTING, 0L, NULL);
	if (hfile != INVALID_HANDLE_VALUE)
	{
		uint32_t file_size = ::GetFileSize(hfile, NULL);
		::CloseHandle(hfile);
		::sprintf(line, "Filesize:   %d\n", file_size);
		renegade_osdep::Write_C_File(file, line, ::strlen(line));
	}

	//
	// The assert message itself
	//
	::sprintf(line, "Assert:     %s\n", message);
	renegade_osdep::Write_C_File(file, line, ::strlen(line));

	renegade_osdep::Close_C_File(file);
}


/***********************************************************************************************
 * Commando_Assert_Handler -- Commando callback function for WWASSERT's                        *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/28/2000  gth : Created.                                                                 *
 *=============================================================================================*/
void Commando_Assert_Handler(const char * message)
{
	if (message == NULL) {
		//
		// bail
		//
		return;
	}

	//
	// TSS092601
	//
	Append_To_Assert_History(message);

	//
	// If the exception handler is try to quit the game then don't show an assert.
	//
	if (Is_Trying_To_Exit()) {
		ExitProcess(0);
	}

	//
	// Hand the message off to the scrolling debug screen
	//
	DebugManager::Display( message );

	//
	//
	//    IF YOU WANT TO DISABLE CERTAIN ACTIONS HERE, USE
	//    THE REGISTRY SWITCHES!!!!!!!!!!!!!
	//
	//
#ifdef WWDEBUG
	Copy_Logs(DebugManager::Get_Version_Number());
#endif // WWDEBUG
	RegistryClass registry( APPLICATION_SUB_KEY_NAME_DEBUG );
	if ( registry.Is_Valid() ) {
		registry.Set_Int( VALUE_NAME_APPLICATION_CRASH_VERSION, 0 );

	}

#ifdef WWDEBUG

   if (cDevOptions::SoundEffectOnAssert.Is_True() &&
		WWAudioClass::Get_Instance() != NULL) {
		//
		// Sound effect
		//
		WWAudioClass::Get_Instance()->Create_Instant_Sound("Debug_Assertion", Matrix3D(1));
   }

   if (cDevOptions::DisplayLogfileOnAssert.Is_True()) {
		//
		// Open up the logfile so that the user can see the assert
		// at the bottom.
		//
		cNetwork::Shell_Command(DebugManager::Logfile_Name());
	}

	//LOG_CALL_STACK;

	if (cDevOptions::BreakToDebuggerOnAssert.Is_True()) {

		if (cDevOptions::ShutdownInputOnAssert.Is_True()) {
			//
			// This input shutdown is to help those of us who still have the
			// DirectInput / debugger problem. For some of us the registry fix
			// doesn't help.
			//
			Input::Shutdown();
		}
																																			/*

									  m
			$m                mm            m
			 "$mmmmm        m$"    mmmmmmm$"
					 """$m   m$    m$""""""
			mmmmmmm$$$$$$$$$"mmmm
		  mmm$$$$$$$$$$$$$$$$$$ m$$$$m  "    m  "
		$$$$$$$$$$$$$$$$$$$$$$  $$$$$$"$$$
		 mmmmmmmmmmmmmmmmmmmmm  $$$$$$$$$$
		 $$$$$$$$$$$$$$$$$$$$$  $$$$$$$"""  m
		 "$$$$$$$$$$$$$$$$$$$$$ $$$$$$  "      "
			  """""""$$$$$$$$$$$m """"
				 mmmmmmmm"  m$   "$mmmmm
			  $$""""""      "$     """"""$$
			m$"               "m           "
                       																												*/

		WWDEBUG_BREAK;
	}

	if (cDevOptions::ExitThreadOnAssert.Is_True()) {
      return;
   }

#endif // WWDEBUG

}

/*
**
*/
void _stdcall AudioTextCallback(AudibleSoundClass *sound_obj, const StringClass &text, uint32_t user_param)
{
	Vector3 red = Vector3( 1, 0.5f, 0.5f );
	StringClass str;
	str.Format( "%s\n", (const char *)text );
	DebugManager::Display_Text( str, red );
}

/*
**
*/
class LoggingFileFactoryClass : public SimpleFileFactoryClass {
public:
	virtual FileClass * Get_File( const char * filename ) {
		FileClass * file = BaseFactory->Get_File( filename );
		Debug_Say(( "FILE_LOG : %s %s\n", filename, ((file==NULL||!file->Is_Available())?"MISSING":"") ));
		return file;
	}
	void Set_Base_Factory( FileFactoryClass * factory ) { BaseFactory = factory; }
private:
	FileFactoryClass * BaseFactory;
};

/*
**
*/
class StrippingFileFactoryClass : public SimpleFileFactoryClass {
public:
	virtual FileClass * Get_File( const char * filename ) {
		if (filename == NULL || filename[0] == 0 || BaseFactory == NULL) {
			return NULL;
		}

		FileClass * file = BaseFactory->Get_File( filename );
		if (file != NULL && file->Is_Available()) {
			return file;
		}

		StringClass stripped(true);
		Strip_Path_From_Filename( stripped, filename );
		if (stripped.Compare_No_Case(filename) == 0) {
			return file;
		}

		if (file != NULL) {
			BaseFactory->Return_File(file);
		}

		return BaseFactory->Get_File( stripped );
	}
	void Set_Base_Factory( FileFactoryClass * factory ) { BaseFactory = factory; }
private:
	FileFactoryClass * BaseFactory;
};

/*
**
*/
SimpleFileFactoryClass	RenegadeWritingFileFactory;

SimpleFileFactoryClass	RenegadeBaseFileFactory;
SimpleFileFactoryClass	RenegadeRootFileFactory;
MixFileFactoryClass	*	AlwaysMixFileFactory;
FileFactoryListClass		_RenegadeFileFactory;
StrippingFileFactoryClass	AudioFileFactory;
LoggingFileFactoryClass		LoggingFileFactory;

/*
**
*/
static void Add_Mix_File_Factories(FileFactoryListClass &factory_list, FileFactoryClass *base_factory, const char *pattern)
{
	WIN32_FIND_DATA find_info = { 0 };
	int32_t keep_going = TRUE;
	HANDLE file_find = NULL;
	for (file_find = ::FindFirstFile(pattern, &find_info);
		 (file_find != INVALID_HANDLE_VALUE) && keep_going;
		  keep_going = ::FindNextFile(file_find, &find_info))
	{
		factory_list.Add_FileFactory(new MixFileFactoryClass(find_info.cFileName, base_factory), find_info.cFileName);
	}

	if (file_find != INVALID_HANDLE_VALUE) {
		::FindClose(file_find);
	}
}

static bool Load_Save_Load_Subsystem_From_File(FileClass *file)
{
	if (file == NULL) {
		return false;
	}

	bool loaded = false;
	if (file->Open(FileClass::READ) && file->Is_Available()) {
		ChunkLoadClass cload(file);
		loaded = SaveLoadSystemClass::Load(cload);
	}
	file->Close();
	return loaded;
}

static bool Load_Save_Load_Subsystem_From_Factory(FileFactoryClass *factory, const char *filename)
{
	if (factory == NULL || filename == NULL) {
		return false;
	}

	FileClass *file = factory->Get_File(filename);
	if (file == NULL) {
		return false;
	}

	const bool loaded = Load_Save_Load_Subsystem_From_File(file);
	factory->Return_File(file);
	return loaded;
}

static bool Load_Save_Load_Subsystem_From_Mix(FileFactoryClass *base_factory, const char *mix_filename, const char *filename)
{
	if (base_factory == NULL || mix_filename == NULL || filename == NULL) {
		return false;
	}

	MixFileFactoryClass mix_factory(mix_filename, base_factory);
	if (!mix_factory.Is_Valid()) {
		return false;
	}

	FileClass *file = mix_factory.Get_File(filename);
	if (file == NULL) {
		return false;
	}

	const bool loaded = Load_Save_Load_Subsystem_From_File(file);
	mix_factory.Return_File(file);
	return loaded;
}

bool Load_Renegade_Strings_Database(void)
{
	TranslateDBClass::Shutdown();
	TranslateDBClass::Initialize();
	if (Load_Save_Load_Subsystem_From_Factory(_TheFileFactory, STRINGS_FILENAME) &&
		TranslateDBClass::Is_Loaded() &&
		TranslateDBClass::Get_Version_Number() == STRINGS_VER) {
		return true;
	}

	TranslateDBClass::Shutdown();
	TranslateDBClass::Initialize();
	return Load_Save_Load_Subsystem_From_Mix(&RenegadeBaseFileFactory, "always.dbs", STRINGS_FILENAME) &&
		TranslateDBClass::Is_Loaded() &&
		TranslateDBClass::Get_Version_Number() == STRINGS_VER;
}

bool Load_Renegade_Conversation_Database(void)
{
	if (Load_Save_Load_Subsystem_From_Factory(_TheFileFactory, CONV_DB_FILENAME)) {
		return true;
	}

	return Load_Save_Load_Subsystem_From_Mix(&RenegadeBaseFileFactory, "always.dbs", CONV_DB_FILENAME);
}

/*
**
*/
void	Construct_Directory_Structure(void)
{
	const GameDataDirectories &directories = Get_Game_Data_Directories();
	const std::string data_dir = renegade_osdep::Trim_Trailing_Path_Separators(directories.Data);
	const std::string save_dir = renegade_osdep::Trim_Trailing_Path_Separators(directories.Save);
	const std::string config_dir = renegade_osdep::Trim_Trailing_Path_Separators(directories.Config);

	//
	//	Create the data directory if necessary
	//
	if (GetFileAttributes (data_dir.c_str()) == 0xFFFFFFFF) {
		::CreateDirectory (data_dir.c_str(), NULL);
	}

	//
	//	Create the save directory if necessary
	//
	if (GetFileAttributes (save_dir.c_str()) == 0xFFFFFFFF) {
		::CreateDirectory (save_dir.c_str(), NULL);
	}

	//
	//	Create the config directory if necessary
	//
	if (GetFileAttributes (config_dir.c_str()) == 0xFFFFFFFF) {
		::CreateDirectory (config_dir.c_str(), NULL);
	}


	return ;
}

static bool Verify_Log_Directory(const StringClass& folder)
{
	if (GetFileAttributes(folder)!=0xffffffff) return true;
	//HANDLE file;
	//file = CreateFile(folder, 0, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	//if (file!=INVALID_HANDLE_VALUE) {
	//	CloseHandle(file);
	//	return true;
	//}

	if (CreateDirectory(folder,NULL)) {
		return true;
	}
	if (GetLastError() == ERROR_ALREADY_EXISTS) {
		return(true);
	}
	return false;
}

static bool Create_Log_File_Name(const StringClass& folder, StringClass& filename,bool use_numbering)
{
	StringClass original(filename);
	if (!use_numbering) {
		filename.Format("%s\\%s",(const char *)folder,(const char *)original);
		return true;
	}
	for (int i=0;i<999;++i) {
		HANDLE file;
		filename.Format("%s\\%3.3d%s",(const char *)folder,i,(const char *)original);
		file = CreateFile(filename, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
		if (file!=INVALID_HANDLE_VALUE) {
			CloseHandle(file);
			return true;
		}
	}
	return false;
}

static void Copy_Log(const StringClass& folder,const char* filename,bool use_numbering)
{
	RawFileClass raw_log_file(filename);
	if (raw_log_file.Is_Available()) {
		int size=raw_log_file.Size();
		if (size) {
			StringClass log_file_name(filename);
			if (Create_Log_File_Name(folder,log_file_name,use_numbering)) {
				uint32_t written;
				HANDLE file;
				file = CreateFile(log_file_name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
				if (INVALID_HANDLE_VALUE != file) {
					raw_log_file.Open();
					uint8_t* memory=new uint8_t[size];
					raw_log_file.Read(memory,size);
					raw_log_file.Close();
					WriteFile(file, memory, size, &written, NULL);
					delete[] memory;
					CloseHandle(file);
				}
			}
		}
	}
}

class CopyThreadClass : public ThreadClass
{
public:
	unsigned Version;

	CopyThreadClass()
		:
		Version(0),
		ThreadClass("LogCopyThread", &Exception_Handler) {}

	void Thread_Function()
	{
		// Write log to network folder

		char computer_name[MAX_COMPUTERNAME_LENGTH + 1];
		uint32_t size = sizeof(computer_name);
		::GetComputerName(computer_name, &size);

		RegistryClass reg(APPLICATION_SUB_KEY_NAME_DEBUG);
		char path[MAX_PATH];
		reg.Get_String("LogPath", path, sizeof(path), "\\\\tanya\\game\\projects\\renegade\\_error_logs");
		strcat(path, "\\");

		StringClass folder_name(0,true);
		folder_name.Format("%s%d.%d",path,Version>>16,Version&0xffff);
		if (!Verify_Log_Directory(folder_name)) return;
		folder_name+="\\";
		folder_name+=computer_name;
		if (!Verify_Log_Directory(folder_name)) return;

		Copy_Log(folder_name,DebugManager::Logfile_Name(),true);		//"_logfile.txt",true);
		Copy_Log(folder_name,"_asserts.txt",true);
		Copy_Log(folder_name,"_except.txt",true);
		Copy_Log(folder_name,"sysinfo.txt",false);
	}
};

static CopyThreadClass & Get_Copy_Thread()
{
	static CopyThreadClass *copy_thread = new CopyThreadClass();
	return *copy_thread;
}

void Copy_Logs(unsigned version)
{
	RegistryClass registry( APPLICATION_SUB_KEY_NAME_DEBUG );
	if ( registry.Is_Valid() ) {
		if (registry.Get_Int( VALUE_NAME_DISABLE_LOG_COPYING,0 )) return;
	}

	CopyThreadClass &copy_thread = Get_Copy_Thread();
	if (copy_thread.Is_Running()) return;
	copy_thread.Version=version;
	copy_thread.Execute();

	int time=TIMEGETTIME();
	while (TIMEGETTIME()-time<5000) {
		if (!copy_thread.Is_Running()) {
			break;
		}
		Sleep(100);
	}
}

void Application_Exception_Callback(void)
{
#ifdef WWDEBUG
	Copy_Logs(DebugManager::Get_Version_Number());
#endif // WWDEBUG
	RegistryClass registry( APPLICATION_SUB_KEY_NAME_DEBUG );
	if ( registry.Is_Valid() ) {
		registry.Set_Int( VALUE_NAME_APPLICATION_CRASH_VERSION, 0 );
	}
}

bool RestartNeeded = true;


/***********************************************************************************************
 * Get_Version_Number -- Collate version information.                                          *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Ptr to var to fill with major version number                                      *
 *           Ptr to var to fill with minor version number                                      *
 *                                                                                             *
 *                                                                                             *
 * OUTPUT:   Nothing                                                                           *
 *                                                                                             *
 * WARNINGS: None                                                                              *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/3/2001 11:26PM ST : Created                                                            *
 *=============================================================================================*/
void Get_Version_Number(uint32_t *major, uint32_t *minor)
{
	// Version info removed per Legal review requirements. LFeenanEA - 8th February 2025
	
	uint32_t version_major = 0;
	uint32_t version_minor = 0;
}


/*
**
*/
#if 0
#define	FIRST_CHAR	'a'
#define	LAST_CHAR	'z'

#include "realcrc.h"
int	CRC_Next( uint8_t ** p, int length ) 
{
	int ret = 0;
	if ( length == -1 ) {
		return 1;
	}
	if ( **p == LAST_CHAR ) {
		*p = *p-1;
		ret |= CRC_Next( p, length-1 );
		*p = *p+1;
		**p = FIRST_CHAR;
	} else {
		**p = **p+1;
	}
	return ret;

}

void CRC_Check( void ) 
{
	Debug_Say(( "CRC_Check\n" ));
	int count = 0;

#define	MAX_STRING	10
#define	GOAL_CRC		65729409

	int start = timeGetTime();

	uint8_t string[MAX_STRING+1];
	for ( int length = 1; length <= MAX_STRING; length++ ) 
	{
		uint8_t * p = &string[length-1];
		string[length] = 0;
		for ( int i = 0; i < length; i++ ) {
			string[i] = FIRST_CHAR;
		}

		while ( 1 ) {
/*			if ( (count & 0x0FFFF) == 0 ) {
				Debug_Say(( "Checking %d \"%s\"\n", count, string ));
			}*/
			int crc = CRC_String( (char *)string );
			if ( crc == GOAL_CRC ) {
				Debug_Say(( "CRC MATCH \"%s\" (count %d) at %d\n\n", string, count, timeGetTime()-start ));
			}
			count++;
			if ( CRC_Next( &p, length-1 ) != 0 ) {
				break;
			}
		}
Debug_Say(( "End length %d (count %d) at %d\n", length, count, timeGetTime()-start ));
	}

//	strcpy( string, "miketheheadlesschickenisgod" );
//	Debug_Say(( "CRC %d\n", crc ));
	return;
}
#endif
/*
**
*/
bool Game_Init(void)
{
	WWMEMLOG(MEM_GAMEINIT);
	Windows_Message_Handler();

	// Set registry key to 1 for the duration of the init. This way we know if the program crashed while the init.
	RegistryClass registry( APPLICATION_SUB_KEY_NAME_DEBUG );
	if ( registry.Is_Valid() ) {
		registry.Set_Int( VALUE_NAME_GAME_INITIALIZATION_IN_PROGRESS, 1 );
		unsigned crash_version=registry.Get_Int( VALUE_NAME_APPLICATION_CRASH_VERSION, 0 );
#ifdef WWDEBUG
		if (crash_version) Copy_Logs(crash_version);
#endif // WWDEBUG
		registry.Set_Int( VALUE_NAME_APPLICATION_CRASH_VERSION, 0 );
	}

	//
	//	Ensure our directory structure exists
	//
	Construct_Directory_Structure ();

	//
	//	Initialize our debugging framework
	//
	DebugManager::Init();
  	DebugManager::Load_Registry_Settings( APPLICATION_SUB_KEY_NAME_DEBUG );
	WWDebug_Install_Assert_Handler(Commando_Assert_Handler);
	BuildInfoClass::Log_Build_Info();

//CRC_Check();

	Get_Version_Number(NULL, NULL);

	const GameDataDirectories &game_data_directories = Get_Game_Data_Directories();

	// setup Writing Factory
	RenegadeWritingFileFactory.Set_Sub_Directory( game_data_directories.Data.c_str() );
	_TheWritingFileFactory = &RenegadeWritingFileFactory;

	RenegadeBaseFileFactory.Set_Sub_Directory( game_data_directories.Data.c_str() );
	RenegadeBaseFileFactory.Append_Sub_Directory( game_data_directories.Save.c_str() );
	RenegadeBaseFileFactory.Append_Sub_Directory( game_data_directories.Config.c_str() );
	RenegadeRootFileFactory.Set_Sub_Directory( game_data_directories.Root.c_str() );

	_TheSimpleFileFactory->Set_Sub_Directory( game_data_directories.Data.c_str() );
	_TheSimpleFileFactory->Append_Sub_Directory( game_data_directories.Save.c_str() );
	_TheSimpleFileFactory->Append_Sub_Directory( game_data_directories.Config.c_str() );

	_TheSimpleFileFactory->Set_Strip_Path( true );

	_RenegadeFileFactory.Add_FileFactory( &RenegadeBaseFileFactory, "" );
	_RenegadeFileFactory.Add_FileFactory( &RenegadeRootFileFactory, "" );
	_RenegadeFileFactory.Add_FileFactory( new MixFileFactoryClass( "Always2.dat", &RenegadeBaseFileFactory ), "Always2.dat" );
	_RenegadeFileFactory.Add_FileFactory( new MixFileFactoryClass( "always.dbs", &RenegadeBaseFileFactory ), "always.dbs" );
	_RenegadeFileFactory.Add_FileFactory( new MixFileFactoryClass( "always.dat", &RenegadeBaseFileFactory ), "always.dat" );

	//
	//	Search for all mix files in the data directory
	//
	Add_Mix_File_Factories(_RenegadeFileFactory, &RenegadeBaseFileFactory, game_data_directories.DataMixPattern.c_str());
	Add_Mix_File_Factories(_RenegadeFileFactory, &RenegadeRootFileFactory, game_data_directories.RootMixPattern.c_str());

	_TheFileFactory = &_RenegadeFileFactory;

	// Logging File Factory
	if ( DebugManager::Is_File_Logging_Enabled() ) {
		LoggingFileFactory.Set_Base_Factory( &_RenegadeFileFactory );
		_TheFileFactory = &LoggingFileFactory;
	}

	AudioFileFactory.Set_Base_Factory( _TheFileFactory );

	//Setup_Mix_File();

	// Lets seed the Random Generator, a little
	int count = TIMEGETTIME() & 0xFF;
	while ( count-- > 0 ) {
		FreeRandom.Get_Int();
	}

	// Thumbnail manager pre init will ensure that thumbnail database
	// is up-to-date.
	bool show_thumbnail_pre_init_dialog = true;
#ifdef WWDEBUG
	show_thumbnail_pre_init_dialog = cDevOptions::ShowThumbnailPreInitDialog.Get();
#endif // WWDEBUG
//	ThumbnailManagerClass::Pre_Init(show_thumbnail_pre_init_dialog);

	//
	// Create an instance of the sound library
	//
	new WWAudioClass(ConsoleBox.Is_Exclusive());
	WWAudioClass::Get_Instance()->Initialize( APPLICATION_SUB_KEY_NAME_SOUND );
	WWAudioClass::Get_Instance()->Set_File_Factory( &AudioFileFactory );
	// Install text callback
	WWAudioClass::Get_Instance()->Register_Text_Callback(AudioTextCallback,0);

	//
	//	Load the multiplayer settings
	//
	MPSettingsMgrClass::Load_Settings ();

	/*
	**
	*/
	WW3DAssetManager * asset_manager = new WW3DAssetManager;
//	asset_manager->Open_Texture_File_Cache("cache_");
	asset_manager->Set_WW3D_Load_On_Demand( true );
	asset_manager->Register_Prototype_Loader(&_ParticleEmitterLoader);
	asset_manager->Register_Prototype_Loader(&_SphereLoader);
	asset_manager->Register_Prototype_Loader(&_RingLoader);
	asset_manager->Register_Prototype_Loader (&_SoundRenderObjLoader);
	asset_manager->Set_Activate_Fog_On_Load (true);

	//GameSettings::Init();

	// Initialize WWMath
	WWMath::Init();

	// Initialize the pathfind system
	PathMgrClass::Initialize ();

	// Initialize WW3D
	switch ( WW3D::Init(MainWindow, NULL, ConsoleBox.Is_Exclusive() ? true : false)) {
	case WW3D_ERROR_OK:	// Success!
		break;
	case WW3D_ERROR_DIRECTX8_INITIALIZATION_FAILED:
	default:
		WWDEBUG_SAY(("WW3D::Init Failed!\r\n"));
		::MessageBox(NULL,
			"DirectX 8.0 or later is required to play C&C:Renegade.",
			"Renegade Graphics Initialization Error.",
			MB_OK);
		return false;
	}

	if (ConsoleBox.Is_Exclusive()) {
		WW3D::Enable_Decals(false);
		DazzleRenderObjClass::Enable_Dazzle_Rendering(false);
	} else {
		if ( WW3D::Registry_Load_Render_Device( APPLICATION_SUB_KEY_NAME_RENDER, true ) != WW3D_ERROR_OK ) {
			WWDEBUG_SAY(("WW3D::Registry_Load_Render_Device Failed!\r\n"));
			return false;
		}

		if ( WW3D::Registry_Save_Render_Device( APPLICATION_SUB_KEY_NAME_RENDER ) != WW3D_ERROR_OK ) {
			WWDEBUG_SAY(("WW3D::Registry_Save_Render_Device Failed!\r\n"));
			return false;
		}
		WW3D::Enable_Static_Sort_Lists (true);
	}
	if (AutoRestart.Get_Restart_Flag() || ServerSettingsClass::Is_Command_Line_Mode() || ConsoleBox.Is_Exclusive()) {
		if (!ConsoleBox.Is_Exclusive()) {
			::ShowWindow( MainWindow, SW_MINIMIZE );	// minimize if we are starting automatically.
		}
		ConsoleBox.Init();
	} else {
		::ShowWindow( MainWindow, SW_SHOW );	// show the (initially hidden) window
	}
	Windows_Message_Handler();

	// Clear screen
	for (int frame=0;frame<3;++frame) {
		WW3D::Begin_Render(true,true,Vector3(0.0f,0.0f,0.0f));
		WW3D::End_Render();
		Windows_Message_Handler();
	}

	ParticleEmitterClass::Set_Default_Remove_On_Complete(false);	// (gth) 09/17/2000 - by default emitters shouldn't self-destruct

	for (int i=0; i<17; i++) {
		ParticleBufferClass::Set_LOD_Max_Screen_Size(i,_ParticleLODScreenSizes[i]);
	}

	if ( cUserOptions::PermitDiagLogging.Is_True() &&
		  DebugManager::Is_Diag_Logging_Enabled() ) {

		DiagLogClass::Init();
	}

	WWPhys::Init();
	WWSaveLoad::Init();

	//
	//	Load the strings table
	//
	Load_Renegade_Strings_Database();
	//TranslateDBClass::Set_Current_Language (TranslateDBClass::LANGID_CHINESE);

	//
	//	Initialize the input control system
	//
	bool dinput_avail = (ConsoleBox.Is_Exclusive()) ? false : true;

	Input::Init(dinput_avail);
	Input::Load_Registry( APPLICATION_SUB_KEY_NAME_CONTROLS );
	#if !defined(FREEDEDICATEDSERVER)
	InputConfigMgrClass::Initialize();
	#endif

	//
	//	Initialize the skin selection framework
	//
	SkinPackageMgrClass::Initialize ();
	ModPackageMgrClass::Initialize ();
	ModPackageMgrClass::Build_List ();

	//
	//	Load the conversation database
	//
	Load_Renegade_Conversation_Database();

	//
	//	Check to make sure the code version matches the strings
	// table version
	//
	if (TranslateDBClass::Get_Version_Number () != STRINGS_VER) {
		MessageBox( 0,
			"This build of Renegade is out of sync with the strings database (strings.tdb).  Strings will be incorrect and may cause the game to crash.",
			"Version Error",
			MB_OK | MB_ICONEXCLAMATION | MB_SETFOREGROUND  );
	}

	//
	//	Note:  Due to interdependencies (yuck!) between these subsystems, here's the
	// order they need to be initialized in:
	//
	//		- Physics Scene Class (via CombatManager::Scene_Init)
	//		- SystemSettings
	//		- RenegadeDialogMgrClass
	//
	//
	CombatManager::Scene_Init();
	if (!ConsoleBox.Is_Exclusive()) {
		SystemSettings::Init();
	}
   RenegadeDialogMgrClass::Initialize();

	cNetwork::Onetime_Init();

	cServerFps::Create_Instance();

	cPlayerManager::Onetime_Init();
	cTeamManager::Onetime_Init();
	cGameData::Onetime_Init();
	cBandwidthGraph::Onetime_Init();

   cNetUtil::Wsa_Init();

	Ensure_Renegade_CheatMgr_Initialized();

	CombatManager::Init(ConsoleBox.Is_Exclusive() ? false : true);

	CampaignManager::Init();

	// This order is also draw and think order
	#if defined(FREEDEDICATEDSERVER)
	GameModeManager::Add( new CombatGameModeClass );
	GameModeManager::Add( new ConsoleGameModeClass );

	GameModeManager::Find( "Console" )->Activate();
	#else
	GameModeManager::Add( new CombatGameModeClass );
	GameModeManager::Add( new LanGameModeClass );
	GameModeManager::Add( new WolGameModeClass );
	GameModeManager::Add( new OverlayGameModeClass );
	GameModeManager::Add( new MenuGameModeClass2 );		// Putting menu after overlay so we see the text
	GameModeManager::Add( new MovieGameModeClass );
	GameModeManager::Add( new ConsoleGameModeClass );
	GameModeManager::Add( new ScoreScreenGameModeClass );
	//GameModeManager::Add( new LobbyGameModeClass );
	GameModeManager::Add( new TextDisplayGameModeClass );
	GameModeManager::Add( new Overlay3DGameModeClass );

	GameModeManager::Find( "Overlay3D" )->Activate();
	GameModeManager::Find( "Overlay" )->Activate();
	GameModeManager::Find( "Console" )->Activate();
	GameModeManager::Find( "Menu" )->Activate();
	GameModeManager::Find( "TextDisplay" )->Activate();
	#endif

	// After TextDisplay is created, install the Display Handler
	#if !defined(FREEDEDICATEDSERVER)
	DebugManager::Set_Display_Handler(&TextDisplayHandler);
	#endif

	//DEADMENU MenuManager::Set_Menu( "Menu_Main" );

	// The legacy Win32 accelerator hookup is intentionally omitted here.
	// The modernized event pump is SDL-based and no longer exposes a WWLIB
	// accelerator registration path on Windows, so loading the resource would
	// be dead setup code.

	//WW3D::Set_Texture_Reduction( 1 );

	//
	//	Initialize the encyclopedia logic
	//
	EncyclopediaMgrClass::Initialize ();

#if (IMMEDIATE_LOAD)
	// Immediately load up the specified level
	GameInitMgrClass::Initialize_SP ();
	GameInitMgrClass::Start_Game (IMMEDIATE_LOAD_LEVELNAME);
#endif

	cDiagnostics::Init();
	//cHelpText::Init();

	//
	// NIC initialization
	//
	cNicEnum::Init();



	if ( registry.Is_Valid() ) {
		registry.Set_Int( VALUE_NAME_GAME_INITIALIZATION_IN_PROGRESS, 0 );
		registry.Set_Int( VALUE_NAME_APPLICATION_CRASH_VERSION, DebugManager::Get_Version_Number() );
	}


#if (IMMEDIATE_LOAD==0)

#if 0	// Not anymore
	//
	//	Start the main menu
	//
	RenegadeDialogMgrClass::Goto_Location (RenegadeDialogMgrClass::LOC_MAIN_MENU);
#else


	//
	// Parse the server settings files if they will be used soon to make sure there are no errors.
	//
	if (ServerSettingsClass::Is_Command_Line_Mode()) {
		if (!ServerSettingsClass::Parse(false)) {
			AutoRestart.Set_Restart_Flag(false);
			Game_Shutdown();
			return (false);
		}
	}

	//
	// If this is a post crash restart (or a FDS starting up) then just go straight into the game.
	//
	if (AutoRestart.Get_Restart_Flag()) {
		AutoRestart.Restart_Game();
	} else if (cGameSpyAdmin::Is_Gamespy_Game()) {
		if (!ConsoleBox.Is_Exclusive()) {
			RenegadeDialogMgrClass::Goto_Location (RenegadeDialogMgrClass::LOC_SPLASH_IN);
		}
	} else {
		#if !defined(FREEDEDICATEDSERVER)
		MovieGameModeClass * mode = (MovieGameModeClass *)GameModeManager::Find ("Movie");
		if ( mode ) {
			mode->Activate();
			mode->Startup_Movies( );
		}
		#endif
	}

#endif


#endif


	//
	// Send our Spy Usage Info off to Gamespy
	//
	GameSpyQnR.TrackUsage();

	return true;
}








/***********************************************************************************************
 * Build_Registry_Location_String -- Get a complete path to a registry location                *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Game base path                                                                    *
 *           Base modifier path                                                                *
 *           Sub path                                                                          *
 *                                                                                             *
 * OUTPUT:   Ptr to complete path                                                              *
 *                                                                                             *
 * WARNINGS: None                                                                              *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/9/2001 3:39PM ST : Created                                                             *
 *=============================================================================================*/
char *Build_Registry_Location_String(char *base, char *modifier, char *sub)
{
	static char _whole_registry_string[1024];

	WWASSERT(base != NULL);
	WWASSERT(sub != NULL);


	if (modifier == NULL) {
		modifier = DefaultRegistryModifier;
	}

	if (base && *base != 0) {
		strcpy(_whole_registry_string, base);
	}
	if (modifier && *modifier != 0) {
		strcat(_whole_registry_string, "\\");
		strcat(_whole_registry_string, modifier);
	}
	if (sub && *sub != 0) {
		strcat(_whole_registry_string, "\\");
		strcat(_whole_registry_string, sub);
	}
	return(_whole_registry_string);
}
