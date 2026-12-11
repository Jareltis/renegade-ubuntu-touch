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
 *                     $Archive:: /Commando/Code/Commando/systemsettings.cpp                  $*
 *                                                                                             *
 *                      $Author:: Byon_g                                                      $*
 *                                                                                             *
 *                     $Modtime:: 2/21/02 10:49a                                              $*
 *                                                                                             *
 *                    $Revision:: 38                                                          $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "systemsettings.h"
#include <cstdlib>
#include "registry.h"
//#include "menuentry.h"
#include "_globals.h"

#include "combat.h"
#include "pscene.h"
#include "consolefunction.h"
#include "ccamera.h"
#include "phys.h"
#include "surfaceeffects.h"
#include "dlgconfigvideotab.h"
#include "shadowmap.h"
#include	"wwstring.h"


/*
**
*/
DynamicVectorClass<SystemSettingEntry *>	SystemSettings::SettingList;

const char *VALUE_NAME_SHADOWS_ENABLED = "Shadows_Enabled";
const char *VALUE_NAME_SHADOW_RECEIVER_DISTANCE_DEBUG = "Shadow_Receiver_Distance_Debug";

namespace
{
	const int RendererDefaultsVersion = 6;
	const char * RendererDefaultsVersionName = "Bgfx_Shadow_Defaults_Version";

	void Upgrade_Renderer_Defaults(const char * sub_key)
	{
		RegistryClass registry(sub_key);
		if (!registry.Is_Valid()) {
			return;
		}

		if (registry.Get_Int(RendererDefaultsVersionName,0) >= RendererDefaultsVersion) {
			return;
		}

		// ubuntu-touch: GGC_SHADOWS_DEFAULT=0 starts a new profile with the renderer's shadow maps off
		// (they cost a phone a third of its frame rate); the setting itself stays the player's choice.
		const char * shadows_default_env = std::getenv("GGC_SHADOWS_DEFAULT");
		const bool shadows_default = (shadows_default_env == NULL) || (std::atoi(shadows_default_env) != 0);
		const bool shadows_enabled = registry.Get_Bool(VALUE_NAME_SHADOWS_ENABLED,shadows_default);

		registry.Set_Bool(VALUE_NAME_SHADOWS_ENABLED,shadows_enabled);

		registry.Set_Int(RendererDefaultsVersionName,RendererDefaultsVersion);
	}
}

/*
**
*/
void	SystemSettings::Apply_All( void )
{
	for ( int index = 0; index < SettingList.Count(); index++ ) {
		SettingList[ index ]->Apply();
	}
}

/*
**
*/
void	SystemSettings::Registry_Save( const char * sub_key )
{
	RegistryClass registry( sub_key );
	if ( registry.Is_Valid() ) {
		for ( int index = 0; index < SettingList.Count(); index++ ) {
			SettingList[ index ]->Registry_Save( registry );
		}
	}
}

void	SystemSettings::Registry_Load( const char * sub_key )
{
	RegistryClass registry( sub_key );
	if ( registry.Is_Valid() ) {
		for ( int index = 0; index < SettingList.Count(); index++ ) {
			SettingList[ index ]->Registry_Load( registry );
		}
	}
}


/*
**
*/
void	SystemSettings::Add_Console_Functions( DynamicVectorClass<ConsoleFunctionClass *> & list )
{
#ifdef WWDEBUG
	for ( int index = 0; index < SettingList.Count(); index++ ) {
		list.Add( SettingList[ index ]->Create_Console_Function() );
	}
#endif
}


/** int32_t ENTRY *********************************************************************************/

class ConsoleFunctionSettingBool : public ConsoleFunctionClass {
public:
	ConsoleFunctionSettingBool( SystemSettingEntryBool	* entry ) : Entry( entry ) {}
	virtual	const char * Get_Name( void )	{ return Entry->Get_Name(); }
	virtual	const char * Get_Help( void )	{ return Entry->Get_Help(); }
	virtual	void Activate( const char * input ) {
		Entry->Set_State( !Entry->Get_State() );
		Print( "%s %s\n", Entry->Get_Name(), Entry->Get_State() ? "ON" : "OFF" );
	}
private:
	SystemSettingEntryBool	* Entry;
};

SystemSettingEntryBool::SystemSettingEntryBool( void ) :
	State( false )
{
}

void	SystemSettingEntryBool::Apply( void )
{
	Set_Bool( State );
	State = Get_Bool();
}

void	SystemSettingEntryBool::Registry_Save( RegistryClass & registry )
{
	registry.Set_Bool( Get_Name(), Get_State() );
}

void	SystemSettingEntryBool::Registry_Load( RegistryClass & registry )
{
	State = Get_Bool();
	Set_State( registry.Get_Bool( Get_Name(), Get_State() ) );
}

ConsoleFunctionClass *	SystemSettingEntryBool::Create_Console_Function()
{
	return new ConsoleFunctionSettingBool( this );
}

bool	SystemSettingEntryBool::Get_State( void )
{
	return State;
}

void	SystemSettingEntryBool::Set_State( bool state )
{
	State = state;
	Set_Bool( State );
	State = Get_Bool();
}


/** SLIDER ENTRY *********************************************************************************/

class ConsoleFunctionSettingSlider : public ConsoleFunctionClass {
public:
	ConsoleFunctionSettingSlider( SystemSettingEntrySlider	* entry ) : Entry( entry ) {}
	virtual	const char * Get_Name( void )	{ return Entry->Get_Name(); }
	virtual	const char * Get_Help( void )	{ return Entry->Get_Help(); }
	virtual	void Activate( const char * input ) {
		Entry->Set_Value( atoi( input ) );
		Print( "%s = %d\n", Entry->Get_Name(), Entry->Get_Value() );
	}
private:
	SystemSettingEntrySlider	* Entry;
};

SystemSettingEntrySlider::SystemSettingEntrySlider( void ) :
	Value( 0 ),
	Min( 0 ),
	Max ( 10 ),
	StepSize( 1 )
{
}

void	SystemSettingEntrySlider::Apply( void )
{
	Set_Slider( Value );
	Value = Get_Slider();
}

void	SystemSettingEntrySlider::Registry_Save( RegistryClass & registry )
{
	registry.Set_Int( Get_Name(), Get_Value() );
}

void	SystemSettingEntrySlider::Registry_Load( RegistryClass & registry )
{
	Value = Get_Slider();
	Set_Value( registry.Get_Int( Get_Name(), Get_Value() ) );
}

ConsoleFunctionClass *	SystemSettingEntrySlider::Create_Console_Function()
{
	return new ConsoleFunctionSettingSlider( this );
}

int	SystemSettingEntrySlider::Get_Value( void )
{
	return Value;
}

void	SystemSettingEntrySlider::Set_Value( int value )
{
	Value = (value > Max ) ? Max : ((value < Min) ? Min : value);
	Set_Slider( Value );
	Value = Get_Slider();
}

/** ENUM ENTRY *********************************************************************************/

class ConsoleFunctionSettingEnum : public ConsoleFunctionClass {
public:
	ConsoleFunctionSettingEnum( SystemSettingEntryEnum	* entry ) : Entry( entry ) {}
	virtual	const char * Get_Name( void )	{ return Entry->Get_Name(); }
	virtual	const char * Get_Help( void )	{ return Entry->Get_Help(); }
	virtual	void Activate( const char * input ) {
		Entry->Set_Selection( input );
		Print( "%s = %s\n", Entry->Get_Name(), Entry->Get_Enum_Name( Entry->Get_Selection() ) );
	}
private:
	SystemSettingEntryEnum	* Entry;
};

SystemSettingEntryEnum::SystemSettingEntryEnum( void ) :
	Selection( 0 )
{
}

void	SystemSettingEntryEnum::Apply( void )
{
	Set_Enum( Selection );
	Selection = Get_Enum();
}

void	SystemSettingEntryEnum::Registry_Save( RegistryClass & registry )
{
	registry.Set_Int( Get_Name(), Get_Selection() );
}

void	SystemSettingEntryEnum::Registry_Load( RegistryClass & registry )
{
	Selection = Get_Enum();
	Set_Selection( registry.Get_Int( Get_Name(), Get_Selection() ) );
}

ConsoleFunctionClass *	SystemSettingEntryEnum::Create_Console_Function()
{
	return new ConsoleFunctionSettingEnum( this );
}

int	SystemSettingEntryEnum::Get_Selection( void )
{
	return Selection;
}

void	SystemSettingEntryEnum::Set_Selection( int selection )
{
	Selection = (selection >= Get_Enum_Count() ) ? Get_Enum_Count()-1 : ((selection < 0) ? 0 : selection);
	Set_Enum( Selection );
	Selection = Get_Enum();
}

void	SystemSettingEntryEnum::Set_Selection( const char * name )
{
	bool found = false;
	for ( int i = 0; i < Get_Enum_Count(); i++ ) {
		if ( stricmp( name, Get_Enum_Name( i ) ) == 0 ) {
			Set_Selection( i );
			found = true;
		}
	}
	if ( !found ) {
		Set_Selection( atoi( name ) );
	}
}


/***********************************************************************************************/

class	SystemSettingEntryWeaponHelp : public SystemSettingEntryBool {
public:
	const char * Get_Name( void )	{ return "Enable_Weapon_Help"; }
	const char * Get_Help( void )	{ return "ENABLE_WEAPON_HELP - toggles weapon aiming help."; }
	virtual bool Get_Bool( void )			{ if ( COMBAT_CAMERA ) return COMBAT_CAMERA->Is_Weapon_Help_Enabled(); return State; }
	virtual void Set_Bool( bool state )	{ if ( COMBAT_CAMERA ) COMBAT_CAMERA->Enable_Weapon_Help( state ); }
};

/***********************************************************************************************/

class	SystemSettingEntryAutoTransitions : public SystemSettingEntryBool {
public:
	const char * Get_Name( void )	{ return "Enable_Auto_Transitions"; }
	const char * Get_Help( void )	{ return "ENABLE_AUTO_TRANSITIONS - toggles automatic doors and transitions."; }
	virtual bool Get_Bool( void )			{ return CombatManager::Are_Transitions_Automatic(); }
	virtual void Set_Bool( bool state )	{ CombatManager::Set_Transitions_Automatic( state ); }
};

/***********************************************************************************************/

class	SystemSettingEntryGammaLevel : public SystemSettingEntrySlider {
public:
	SystemSettingEntryGammaLevel( void ) {
		Set_Range( GAMMA_SLIDER_MIN, GAMMA_SLIDER_MAX );
		Set_Step_Size( 1 );
		Set_Value( GAMMA_SLIDER_DEFAULT );
	}
	const char * Get_Name( void )	{ return "Gamma_Correction"; }
	const char * Get_Help( void )	{ formatstring.Format ("GAMMA_CORRECTION [%d..%d] - Adjusts gamma correction curve for the display.", GAMMA_SLIDER_MIN, GAMMA_SLIDER_MAX); return (formatstring); }
	
	int	Get_Slider( void )		{ Value = DlgConfigVideoTabClass::Get_Gamma (); return Value; }
	void	Set_Slider( int value )	{ DlgConfigVideoTabClass::Set_Gamma (value); }
	void	Registry_Save				( RegistryClass & registry ) { registry.Set_Int (Get_Name (), Get_Slider ()); }

protected:
	StringClass formatstring;
};


/***********************************************************************************************/

class	SystemSettingEntryBrightnessLevel : public SystemSettingEntrySlider {
public:
	SystemSettingEntryBrightnessLevel( void ) {
		Set_Range( BRIGHTNESS_SLIDER_MIN, BRIGHTNESS_SLIDER_MAX );
		Set_Step_Size( 1 );
		Set_Value( BRIGHTNESS_SLIDER_DEFAULT );
	}
	const char * Get_Name( void )	{ return "Brightness"; }
	const char * Get_Help( void )	{ formatstring.Format ("BRIGHTNESS [%d..%d] - Adjusts brightness for the display.", BRIGHTNESS_SLIDER_MIN, BRIGHTNESS_SLIDER_MAX); return (formatstring); }
	
	int	Get_Slider( void )		{ Value = DlgConfigVideoTabClass::Get_Brightness (); return Value; }
	void	Set_Slider( int value )	{ DlgConfigVideoTabClass::Set_Brightness (value); }
	void	Registry_Save				( RegistryClass & registry ) { registry.Set_Int (Get_Name (), Get_Slider ()); }

protected:
	StringClass formatstring;
};

/***********************************************************************************************/

class	SystemSettingEntryContrastLevel : public SystemSettingEntrySlider {
public:
	SystemSettingEntryContrastLevel( void ) {
		Set_Range( CONTRAST_SLIDER_MIN, CONTRAST_SLIDER_MAX );
		Set_Step_Size( 1 );
		Set_Value( CONTRAST_SLIDER_DEFAULT );
	}
	const char * Get_Name( void )	{ return "Contrast"; }
	const char * Get_Help( void )	{ formatstring.Format ("CONTRAST [%d..%d] - Adjusts contrast for the display.", CONTRAST_SLIDER_MIN, CONTRAST_SLIDER_MAX); return (formatstring); }

	int	Get_Slider( void )		{ Value = DlgConfigVideoTabClass::Get_Contrast (); return Value; }
	void	Set_Slider( int value )	{ DlgConfigVideoTabClass::Set_Contrast (value); }
	void	Registry_Save				( RegistryClass & registry ) { registry.Set_Int (Get_Name (), Get_Slider ()); }

protected:
	StringClass formatstring;
};


/***********************************************************************************************/

class	SystemSettingEntryTextureResolution : public SystemSettingEntrySlider {
public:
	SystemSettingEntryTextureResolution( void ) {
		Set_Range( 0, 7 );
		Set_Step_Size( 1 );
		Set_Value( 0 );
	}
	const char * Get_Name( void )	{ return "Texture_Resolution"; }
	const char * Get_Help( void )	{ return "TEXTURE_RESOLUTION [0..7] - sets the texture resolution."; }
	virtual int Get_Slider( void )			{ return WW3D::Get_Texture_Reduction(); }
	virtual void Set_Slider( int value )	{ if ( WW3D::Get_Texture_Reduction() != value ) { WW3D::Set_Texture_Reduction( value ); } }

};


/***********************************************************************************************/

class	SystemSettingEntryDynamicLODBudget : public SystemSettingEntrySlider {
public:
	SystemSettingEntryDynamicLODBudget( void ) {
		Set_Range( 100, 100000 );
		Set_Step_Size( 100 );
		Set_Value( 10000 );
	}
	const char * Get_Name( void )	{ return "Dynamic_LOD_Budget"; }
	const char * Get_Help( void )	{ return "DYNAMIC_LOD_BUDGET <n> - sets the Dynamic LOD Budget."; }
	virtual int Get_Slider( void )	{
		int scount,dcount = Value;
		if ( PhysicsSceneClass::Get_Instance() ) {
			PhysicsSceneClass::Get_Instance()->Get_Polygon_Budgets(&scount,&dcount);
		}
		return dcount;
	}
	virtual void Set_Slider( int value ) {
		if ( PhysicsSceneClass::Get_Instance() ) {
			int scount,dcount;
			PhysicsSceneClass::Get_Instance()->Get_Polygon_Budgets(&scount,&dcount);
			PhysicsSceneClass::Get_Instance()->Set_Polygon_Budgets(scount,value);
		}
	}
};

/***********************************************************************************************/

class	SystemSettingEntryStaticLODBudget : public SystemSettingEntrySlider {
public:
	SystemSettingEntryStaticLODBudget( void ) {
		Set_Range( 100, 10000 );
		Set_Step_Size( 100 );
		Set_Value( 3000 );
	}
	const char * Get_Name( void )	{ return "Static_LOD_Budget"; }
	const char * Get_Help( void )	{ return "STATIC_LOD_BUDGET <n> - sets the Static LOD Budget."; }
	virtual int Get_Slider( void )	{
		int dcount,scount = Value;
		if ( PhysicsSceneClass::Get_Instance() ) {
			PhysicsSceneClass::Get_Instance()->Get_Polygon_Budgets(&scount,&dcount);
		}
		return scount;
	}
	virtual void Set_Slider( int value ) {
		if ( PhysicsSceneClass::Get_Instance() ) {
			int scount,dcount;
			PhysicsSceneClass::Get_Instance()->Get_Polygon_Budgets(&scount,&dcount);
			PhysicsSceneClass::Get_Instance()->Set_Polygon_Budgets(value,dcount);
		}
	}
};

/***********************************************************************************************/

class	SystemSettingEntryShadowsEnabled : public SystemSettingEntryBool {
public:
	const char * Get_Name( void )	{ return VALUE_NAME_SHADOWS_ENABLED; }
	const char * Get_Help( void )	{ return "SHADOWS_ENABLED - toggles renderer-owned shadows."; }
	virtual bool Get_Bool( void )	{ if (COMBAT_SCENE) return COMBAT_SCENE->Are_Shadows_Enabled(); return State; }
	virtual void Set_Bool( bool state ) { if (COMBAT_SCENE) COMBAT_SCENE->Set_Shadows_Enabled(state); }
};

/***********************************************************************************************/

class	SystemSettingEntryShadowReceiverDistanceDebug : public SystemSettingEntryBool {
public:
	const char * Get_Name( void )	{ return VALUE_NAME_SHADOW_RECEIVER_DISTANCE_DEBUG; }
	const char * Get_Help( void )	{ return "SHADOW_RECEIVER_DISTANCE_DEBUG - toggles the shadow receiver debug draw mode."; }
	virtual bool Get_Bool( void )	{ return ShadowMapManager::Is_Receiver_Debug_Enabled(); }
	virtual void Set_Bool( bool state ) { ShadowMapManager::Set_Receiver_Debug_Enabled(state); }
};

/***********************************************************************************************/

class	SystemSettingEntrySurfaceEffectDetail: public SystemSettingEntryEnum {
public:
	const char * Get_Name( void )	{ return "Surface_Effect_Detail"; }
	const char * Get_Help( void )	{ return "SURFACE_EFFECT_DETAIL <level> - 0=off 1=no emitters 2=full"; }
	virtual	int Get_Enum( void ) { return SurfaceEffectsManager::Get_Mode (); }
	virtual	void Set_Enum( int value ) { SurfaceEffectsManager::Set_Mode ((SurfaceEffectsManager::MODE)value); }
	virtual	int Get_Enum_Count( void ) { return 3; }
	virtual	const char * Get_Enum_Name( int selection ) {
		static const char * names[ 3 ] = { "Off", "No Emitters", "Full" };
		return names[ selection ];
	}
};

class	SystemSettingEntryTextureFilterMode : public SystemSettingEntryEnum {
public:
	const char * Get_Name( void )	{ return "Texture_Filter_Mode"; }
	const char * Get_Help( void )	{ return "TEXTURE_FILTER_MODE <mode> - 0=bilinear 1=trilinear 2=anisotropic."; }
	virtual	int Get_Enum( void ) { return WW3D::Get_Texture_Filter(); }
	virtual	void Set_Enum( int selection ) {
		WW3D::Set_Texture_Filter( selection );
	}
	virtual	int Get_Enum_Count( void ) { return 3; }
	virtual	const char * Get_Enum_Name( int selection ) {
		static const char * names[ 3 ] = { "Bilinear", "Trilinear", "Anisotropic" };
		return names[ selection ];
	}
};

/***********************************************************************************************/

class	SystemSettingEntryDifficulty : public SystemSettingEntryEnum {
public:
	SystemSettingEntryDifficulty( void ) {	Selection = Get_Enum(); }
	const char * Get_Name( void )	{ return "Difficulty"; }
	const char * Get_Help( void )	{ return "DIFFICULTY [0..2] - sets the difficulty level."; }
	virtual int Get_Enum( void )			{ return CombatManager::Get_Difficulty_Level(); }
	virtual void Set_Enum( int value )	{ CombatManager::Set_Difficulty_Level( value ); }
	virtual	int Get_Enum_Count( void ) { return 3; }
	virtual	const char * Get_Enum_Name( int selection ) {
		static const char * names[ 3 ] = { "Easy", "Average", "Difficult" };
		return names[ selection ];
	}
};

/***********************************************************************************************/

void SystemSettings::Init( void )
{
	Upgrade_Renderer_Defaults(APPLICATION_SUB_KEY_NAME_SYSTEM_SETTINGS);

	Add_Setting( new SystemSettingEntryTextureResolution );
	Add_Setting( new SystemSettingEntryDynamicLODBudget );
	Add_Setting( new SystemSettingEntryStaticLODBudget );
	Add_Setting( new SystemSettingEntryShadowsEnabled );
	Add_Setting( new SystemSettingEntryShadowReceiverDistanceDebug );

//	Add_Setting( new SystemSettingEntryTextureCompressionMode );
	Add_Setting( new SystemSettingEntryTextureFilterMode );
//	Add_Setting( new SystemSettingEntryTextureThumbnailMode );
//	Add_Setting( new SystemSettingEntryWeaponHelp );
	Add_Setting( new SystemSettingEntryAutoTransitions );
	Add_Setting( new SystemSettingEntryDifficulty );
	Add_Setting( new SystemSettingEntrySurfaceEffectDetail )	;
	Add_Setting( new SystemSettingEntryGammaLevel )	;
	Add_Setting( new SystemSettingEntryBrightnessLevel )	;
	Add_Setting( new SystemSettingEntryContrastLevel )	;

	Registry_Load( APPLICATION_SUB_KEY_NAME_SYSTEM_SETTINGS );
}

void SystemSettings::Shutdown( void )
{
	Registry_Save( APPLICATION_SUB_KEY_NAME_SYSTEM_SETTINGS );

	/*
	** Free the system setting so they don't look like memory leaks when we exit. ST - 6/11/2001 8:32PM
	*/
	while (SettingList.Count()) {
		delete SettingList[0];
		SettingList.Delete(0);
	}
}














/*
#if DEADMENU
//
//
//
MenuEntryClass	* SystemSettings::Create_Menu_Entry( const char * setting_name )
{
	for ( int index = 0; index < SettingList.Count(); index++ ) {
		if ( !stricmp( SettingList[ index ]->Get_Name(), setting_name ) ) {
			MenuEntryClass	* entry = SettingList[ index ]->Create_Menu_Entry();
			if ( entry ) {
				entry->Set_Name( setting_name );
			}
			return entry;
		}
	}
	return NULL;
}
#endif //DEADMENU

#if DEADMENU
class	MenuEntrySettingBool : public MenuEntryToggleClass {
public:
	MenuEntrySettingBool( SystemSettingEntryBool	* entry ) : Entry( entry ) {}
	virtual	bool	Get_State( void )	{ return Entry->Get_State(); }
	virtual	void	Toggle( void )		{ Entry->Set_State( !Entry->Get_State() ); }
private:
	SystemSettingEntryBool	* Entry;
};
#endif // DEADMENU

#if DEADMENU
MenuEntryClass	*	SystemSettingEntryBool::Create_Menu_Entry( void )
{
	return new MenuEntrySettingBool( this );
}
#endif // DEADMENU

#if DEADMENU
class	MenuEntrySettingSlider : public MenuEntryIntSliderClass {
public:
	MenuEntrySettingSlider( SystemSettingEntrySlider	* entry ) : Entry( entry ) {}
	virtual	int	Get_Value( void )			{ return Entry->Get_Value(); }
	virtual	void	Set_Value( int value )	{ Entry->Set_Value( value ); }
	virtual	int	Get_Step_Size( void )	{ return Entry->Get_Step_Size(); }

private:
	SystemSettingEntrySlider	* Entry;
};
#endif // DEADMENU

#if DEADMENU
MenuEntryClass	*	SystemSettingEntrySlider::Create_Menu_Entry( void )
{
	return new MenuEntrySettingSlider( this );
}
#endif // DEADMENU


#if DEADMENU
class	MenuEntrySettingEnum : public MenuEntryEnumClass {
public:
	MenuEntrySettingEnum( SystemSettingEntryEnum	* entry ) : Entry( entry ) {}
	virtual	const char * Get_Selection_Name( void )
	{
		return Entry->Get_Enum_Name( Entry->Get_Selection() );
	}
	virtual	void	Activate( void )
	{
		int selection = Entry->Get_Selection() + 1;
		if ( selection == Entry->Get_Enum_Count() ) {
			selection = 0;
		}
		Entry->Set_Selection( selection );
	}
private:
	SystemSettingEntryEnum	* Entry;
};
#endif // DEADMENU

#if DEADMENU
MenuEntryClass	*	SystemSettingEntryEnum::Create_Menu_Entry( void )
{
	return new MenuEntrySettingEnum( this );
}
#endif // DEADMENU

*/
