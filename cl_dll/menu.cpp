/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*
*	This product contains software technology licensed from Id
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc.
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//
// menu.cpp
//
// generic menu handler
//
#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "com_weapons.h"

#include <string.h>
#include <stdio.h>
#include "draw_util.h"
#include "strl.h"

//#include "vgui_TeamFortressViewport.h"

#define MAX_MENU_STRING	512

char g_szMenuString[MAX_MENU_STRING];
char g_szPrelocalisedMenuString[MAX_MENU_STRING];

int KB_ConvertString( char *in, char **ppout );

#include "voice_status.h"

// X CLIENT: o'yinchini bloklash / shikoyat menyusi (bt_block). Server menyusi emas - tanlov shu yerda bajariladi.
// Bloklash = chat yashiriladi (nik bo'yicha, bt_blocked cvar'ida saqlanadi). Ovoz ham o'chiriladi, lekin faqat
// dvijok bu o'yinchiga alohida identifikator bergan bo'lsa (ba'zi serverlarda hammaniki bir xil - boshqalar ham o'chib qolmasin).
// Shikoyat = engine.log ga "BT: report" qatori yoziladi, ilova uni o'qib saytga yuboradi.
static bool bt_local = false, bt_report = false;
static int bt_page = 0, bt_slots[8];
static cvar_t *bt_blocked = NULL;

static void BT_CleanName( const char *in, char *out, int size )
{
	int o = 0;
	for( const char *c = in; c && *c && o < size - 1; c++ )
		if( *c != '"' && *c != '|' && *c != ';' && *c != '\n' && *c != '\r' ) out[o++] = *c;
	out[o] = 0;
}

bool BT_IsBlockedName( const char *name )
{
	if( !bt_blocked || !bt_blocked->string || !bt_blocked->string[0] || !name || !name[0] ) return false;
	char nm[64], key[70];
	BT_CleanName( name, nm, sizeof( nm ));
	if( !nm[0] ) return false;
	snprintf( key, sizeof( key ), "|%s|", nm );
	char all[1100];
	snprintf( all, sizeof( all ), "|%s|", bt_blocked->string );
	return strstr( all, key ) != NULL;
}

static void BT_SetBlockedName( const char *name, bool on )
{
	if( !bt_blocked ) return;
	char nm[64];
	BT_CleanName( name, nm, sizeof( nm ));
	if( !nm[0] ) return;
	char out[1024] = "";
	const char *src = bt_blocked->string ? bt_blocked->string : "";
	char tmp[1024];
	strlcpy( tmp, src, sizeof( tmp ));
	for( char *t = strtok( tmp, "|" ); t; t = strtok( NULL, "|" ))
	{
		if( !strcmp( t, nm )) continue;
		if( strlen( out ) + strlen( t ) + 2 >= 900 ) break; // eng eski bloklar o'rniga yangisi
		if( out[0] ) strlcat( out, "|", sizeof( out ));
		strlcat( out, t, sizeof( out ));
	}
	if( on )
	{
		char res[1024];
		snprintf( res, sizeof( res ), "%s%s%s", nm, out[0] ? "|" : "", out );
		strlcpy( out, res, sizeof( out ));
		out[950] = 0;
	}
	gEngfuncs.Cvar_Set( "bt_blocked", out );
}

// Ovozni faqat identifikatori noyob o'yinchida o'chiramiz
static void BT_VoiceBlock( int idx, bool on )
{
	if( !GetClientVoice()) return;
	char id[16], other[16], zero[16] = { 0 };
	if( !gEngfuncs.GetPlayerUniqueID( idx, id ) || !memcmp( id, zero, 16 )) return;
	for( int i = 1; i <= MAX_PLAYERS; i++ )
		if( i != idx && gEngfuncs.GetPlayerUniqueID( i, other ) && !memcmp( id, other, 16 )) return;
	GetClientVoice()->SetPlayerBlockedState( idx, on );
}

static int BT_Lang( void )
{
	const char *l = gEngfuncs.pfnGetCvarString( "ui_language" );
	if( l && !strcmp( l, "russian" )) return 1;
	if( l && !strcmp( l, "uzbek" )) return 0;
	return 2;
}

static void BT_BlockMenu( void )
{
	static const char *tt[3][7] = {
		{ "O'yinchini bloklash (chat va ovoz)", "O'yinchiga shikoyat", "[bloklangan]", "Keyingi sahifa", "Shikoyat rejimi", "Yopish", "Serverda boshqa o'yinchi yo'q" },
		{ "Заблокировать игрока (чат и голос)", "Пожаловаться на игрока", "[заблокирован]", "Следующая страница", "Режим жалобы", "Закрыть", "Других игроков нет" },
		{ "Block player (chat and voice)", "Report player", "[blocked]", "Next page", "Report mode", "Close", "No other players" } };
	const int L = BT_Lang();
	int list[MAX_PLAYERS + 1], n = 0;
	for( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		GetPlayerInfo( i, &g_PlayerInfoList[i] );
		if( !g_PlayerInfoList[i].name || !g_PlayerInfoList[i].name[0] || g_PlayerInfoList[i].thisplayer ) continue;
		list[n++] = i;
	}
	if( bt_page * 7 >= n ) bt_page = 0;
	char buf[MAX_MENU_STRING];
	snprintf( buf, sizeof( buf ), "%s\n\n", tt[L][bt_report ? 1 : 0] );
	int bits = 0;
	for( int k = 0; k < 7; k++ )
	{
		int j = bt_page * 7 + k;
		if( j >= n ) break;
		int idx = list[j];
		bt_slots[k] = idx;
		bool blk = BT_IsBlockedName( g_PlayerInfoList[idx].name );
		char line[96];
		snprintf( line, sizeof( line ), "%d. %.40s %s\n", k + 1, g_PlayerInfoList[idx].name, blk ? tt[L][2] : "" );
		strlcat( buf, line, sizeof( buf ));
		bits |= 1 << k;
	}
	if( !n ) { strlcat( buf, tt[L][6], sizeof( buf )); strlcat( buf, "\n", sizeof( buf )); }
	char line[96];
	if( n > 7 ) { snprintf( line, sizeof( line ), "\n8. %s\n", tt[L][3] ); strlcat( buf, line, sizeof( buf )); bits |= 1 << 7; }
	snprintf( line, sizeof( line ), "%s9. %s: %s\n0. %s\n", n > 7 ? "" : "\n", tt[L][4], bt_report ? "ON" : "OFF", tt[L][5] );
	strlcat( buf, line, sizeof( buf ));
	bits |= ( 1 << 8 ) | ( 1 << 9 );

	strlcpy( g_szMenuString, buf, sizeof( g_szMenuString ));
	gHUD.m_Menu.m_bitsValidSlots = bits;
	gHUD.m_Menu.m_flShutoffTime = -1;
	gHUD.m_Menu.m_fWaitingForMore = 0;
	gHUD.m_Menu.ShowVGUIMenu( MENU_NUMERICAL_MENU );
	gHUD.m_Menu.m_fMenuDisplayed = 1;
	gHUD.m_Menu.m_iFlags |= HUD_DRAW;
	bt_local = true;
}

static void BT_BlockMenu_f( void )
{
	bt_page = 0;
	BT_BlockMenu();
}

static void BT_BlockSelect( int item )
{
	static const char *tt[3][4] = {
		{ "%s bloklandi: chat va ovozi ko'rinmaydi", "%s blokdan chiqarildi", "Shikoyat qabul qilindi: %s (ilovaga qaytganda yuboriladi)", "" },
		{ "%s заблокирован: чат и голос скрыты", "%s разблокирован", "Жалоба принята: %s (отправится при возврате в приложение)", "" },
		{ "%s blocked: chat and voice hidden", "%s unblocked", "Report saved: %s (sent when you return to the app)", "" } };
	const int L = BT_Lang();
	bt_local = false;
	gHUD.m_Menu.UserCmd_OldStyleMenuClose();
	if( item >= 1 && item <= 7 )
	{
		int idx = bt_slots[item - 1];
		GetPlayerInfo( idx, &g_PlayerInfoList[idx] );
		const char *nm = g_PlayerInfoList[idx].name;
		if( !nm || !nm[0] ) return;
		char msg[160];
		if( bt_report )
		{
			char safe[64]; int o = 0;
			for( const char *c = nm; *c && o < 60; c++ ) if( *c != '"' && *c != '\n' && *c != '\r' ) safe[o++] = *c;
			safe[o] = 0;
			gEngfuncs.Con_Printf( "BT: report \"%s\"\n", safe );
			snprintf( msg, sizeof( msg ), tt[L][2], safe );
		}
		else
		{
			bool blk = !BT_IsBlockedName( nm );
			BT_SetBlockedName( nm, blk );
			BT_VoiceBlock( idx, blk );
			snprintf( msg, sizeof( msg ), tt[L][blk ? 0 : 1], nm );
		}
		gEngfuncs.pfnCenterPrint( msg );
	}
	else if( item == 8 ) { bt_page++; BT_BlockMenu(); }
	else if( item == 9 ) { bt_report = !bt_report; BT_BlockMenu(); }
}

void Touch_CloseMenu()
{
	gMobileAPI.pfnTouchRemoveButton( "_menu_*" );
	gMobileAPI.pfnTouchSetClientOnly( 0 );
}

int CHudMenu :: Init( void )
{
	gHUD.AddHudElem( this );

	HOOK_MESSAGE( gHUD.m_Menu, ShowMenu );
	HOOK_MESSAGE( gHUD.m_Menu, VGUIMenu );
	HOOK_MESSAGE( gHUD.m_Menu, BuyClose );
	HOOK_MESSAGE( gHUD.m_Menu, AllowSpec );
	HOOK_COMMAND( gHUD.m_Menu, "client_buy_open", OldStyleMenuOpen );
	HOOK_COMMAND( gHUD.m_Menu, "client_buy_close", OldStyleMenuClose );
	HOOK_COMMAND( gHUD.m_Menu, "showvguimenu", ShowVGUIMenu );
	gEngfuncs.pfnAddCommand( "bt_block", BT_BlockMenu_f );
	bt_blocked = CVAR_CREATE( "bt_blocked", "", FCVAR_ARCHIVE );

	_extended_menus = CVAR_CREATE("_extended_menus", "1", FCVAR_ARCHIVE);

	InitHUDData();

	m_bAllowSpec = true; // by default, spectating is allowed

	return 1;
}

void CHudMenu :: InitHUDData( void )
{
	m_fMenuDisplayed = 0;
	m_bitsValidSlots = 0;
	Reset();
}

void CHudMenu :: Reset( void )
{
	g_szPrelocalisedMenuString[0] = 0;
	m_fWaitingForMore = FALSE;
}

int CHudMenu :: VidInit( void )
{
	return 1;
}

int CHudMenu :: Draw( float flTime )
{
	// check for if menu is set to disappear
	if ( m_flShutoffTime > 0 )
	{
		if ( m_flShutoffTime <= gHUD.m_flTime )
		{  // times up, shutoff
			UserCmd_OldStyleMenuClose();
			return 1;
		}
	}

	// don't draw the menu if the scoreboard is being shown
	//if ( gViewPort && gViewPort->IsScoreBoardVisible() )
		//return 1;

	// draw the menu, along the left-hand side of the screen

	// count the number of newlines
	int nlc = 0;
	int i;
	for ( i = 0; i < MAX_MENU_STRING && g_szMenuString[i] != '\0'; i++ )
	{
		if ( g_szMenuString[i] == '\n' )
			nlc++;
	}

	// center it
	int y = (ScreenHeight/2) - ((nlc/2)*12) - 40; // make sure it is above the say text
	int x = 20;

	i = 0;
	while ( i < MAX_MENU_STRING && g_szMenuString[i] != '\0' )
	{
		DrawUtils::DrawHudString( x, y, 320, g_szMenuString + i, 255, 255, 255 );
		y += 24;

		while ( i < MAX_MENU_STRING && g_szMenuString[i] != '\0' && g_szMenuString[i] != '\n' )
			i++;
		if ( g_szMenuString[i] == '\n' )
			i++;
	}

	return 1;
}

// selects an item from the menu
void CHudMenu :: SelectMenuItem( int menu_item )
{
	if( bt_local ) { if( menu_item > 0 && menu_item <= 10 && ( m_bitsValidSlots & ( 1 << ( menu_item - 1 )))) BT_BlockSelect( menu_item ); return; }
	// if menu_item is in a valid slot,  send a menuselect command to the server
	if ( (menu_item > 0) && (m_bitsValidSlots & (1 << (menu_item-1))) )
	{
		char szbuf[32];
		sprintf( szbuf, "menuselect %d\n", menu_item );
		ClientCmd( szbuf );

		UserCmd_OldStyleMenuClose();
	}
}


// Message handler for ShowMenu message
// takes four values:
//		short: a bitfield of keys that are valid input
//		char : the duration, in seconds, the menu should stay up. -1 means is stays until something is chosen.
//		byte : a boolean, TRUE if there is more string yet to be received before displaying the menu, FALSE if it's the last string
//		string: menu string to display
// if this message is never received, then scores will simply be the combined totals of the players.
int CHudMenu :: MsgFunc_ShowMenu( const char *pszName, int iSize, void *pbuf )
{
	char *temp = NULL, *menustring;

	BufferReader reader( pszName, pbuf, iSize );

	bt_local = false; // server o'z menyusini ochdi
	m_bitsValidSlots = reader.ReadShort();
	int DisplayTime = reader.ReadChar();
	int NeedMore = reader.ReadByte();

	if ( DisplayTime > 0 )
		m_flShutoffTime = DisplayTime + gHUD.m_flTime;
	else
		m_flShutoffTime = -1;

	if ( !m_bitsValidSlots )
	{
		UserCmd_OldStyleMenuClose(); // no valid slots means that the menu should be turned off
		return 1;
	}

	menustring = reader.ReadString();

	// X CLIENT: server eski uslubdagi (matnli) komanda/klass menyusini yuborsa ham - botlardagidek
	// chiroyli oynani ko'rsatamiz (raqamli panel emas). jointeam / joinclass serverda baribir ishlaydi.
	if( !m_fWaitingForMore && g_pMenu && !UseOldTouchMenusEnabled() )
	{
		if( !strncmp( menustring, "#Team_Select", 12 ) || !strncmp( menustring, "#IG_Team_Select", 15 ) )
		{
			ShowVGUIMenu( MENU_TEAM );
			return 1;
		}
		if( !strncmp( menustring, "#Terrorist_Select", 17 ) )
		{
			ShowVGUIMenu( MENU_CLASS_T );
			return 1;
		}
		if( !strncmp( menustring, "#CT_Select", 10 ) )
		{
			ShowVGUIMenu( MENU_CLASS_CT );
			return 1;
		}
	}

	// menu will be replaced by scripted touch config
	// so execute it and exit
	if( _extended_menus->value != 0.0f )
	{
		if( !strncmp(menustring, "#Radio", 6 ) )
		{
			if( menustring[6] == 'A' )
			{
				ShowVGUIMenu(MENU_RADIOA); return 1;
			}
			else if( menustring[6] == 'B' )
			{
				ShowVGUIMenu(MENU_RADIOB); return 1;
			}
			else if( menustring[6] == 'C' )
			{
				ShowVGUIMenu(MENU_RADIOC); return 1;
			}
			else ShowVGUIMenu( MENU_NUMERICAL_MENU ); // we just show touch screen numbers
		}
		else ShowVGUIMenu(MENU_NUMERICAL_MENU);
	}
	else ShowVGUIMenu(MENU_NUMERICAL_MENU);

	if ( !m_fWaitingForMore ) // this is the start of a new menu
	{
		strlcpy( g_szPrelocalisedMenuString, menustring, sizeof( g_szPrelocalisedMenuString ) );
	}
	else
	{  // append to the current menu string
		strlcat( g_szPrelocalisedMenuString, menustring, sizeof( g_szPrelocalisedMenuString ) );
	}

	if ( !NeedMore )
	{  // we have the whole string, so we can localise it now
		strlcpy( g_szMenuString, gHUD.m_TextMessage.BufferedLocaliseTextString( g_szPrelocalisedMenuString ), sizeof( g_szMenuString ) );
		// Swap in characters
		if ( KB_ConvertString( g_szMenuString, &temp ) )
		{
			strlcpy( g_szMenuString, temp, sizeof( g_szMenuString ) );
			free( temp );
		}
	}

	m_fMenuDisplayed = 1;
	m_iFlags |= HUD_DRAW;

	m_fWaitingForMore = NeedMore;

	return 1;
}

int CHudMenu::MsgFunc_VGUIMenu( const char *pszName, int iSize, void *pbuf )
{
	BufferReader reader( pszName, pbuf, iSize );

	int menuType = reader.ReadByte();
	m_bitsValidSlots = reader.ReadShort(); // is ignored

	ShowVGUIMenu(menuType);
	return 1;
}

int CHudMenu::MsgFunc_BuyClose(const char *pszName, int iSize, void *pbuf)
{
	Touch_CloseMenu();

	if (g_pMenu)
		g_pMenu->HideVGUIMenu();

	return 1;
}

int CHudMenu::MsgFunc_AllowSpec(const char *pszName, int iSize, void *pbuf)
{
	BufferReader reader( pszName, pbuf, iSize );

	m_bAllowSpec = (bool)reader.ReadByte();

	return 1;
}

void CHudMenu::UserCmd_OldStyleMenuOpen()
{
	m_flShutoffTime = -1; // stay open until user will not close it
	strlcpy( g_szMenuString, gHUD.m_TextMessage.BufferedLocaliseTextString("Buy"), sizeof( g_szMenuString ) );
}

void CHudMenu::UserCmd_OldStyleMenuClose()
{
	m_fMenuDisplayed = 0; // no valid slots means that the menu should be turned off
	m_iFlags &= ~HUD_DRAW;

	Touch_CloseMenu();
}

// lol, no real VGUI here
// it's really good only for touchscreen

void CHudMenu::ShowVGUIMenu( int menuType )
{
	int team = g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber;
	int haveCancel = team != TEAM_UNASSIGNED ? 1 : 0;

	if( g_pMenu && !UseOldTouchMenusEnabled() )
	{
		switch( menuType )
		{
		case MENU_TEAM:
		{
			int param = 0;
			if( m_bAllowSpec )
			{
				if( g_iTeamNumber == TEAM_UNASSIGNED ||
					g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].dead ||
					!g_iFreezeTimeOver )
				{
					param |= 1 << 0;
				}
			}

			if( IsASMapType() && g_iTeamNumber == TEAM_CT )
				param |= 1 << 1;

			if( haveCancel )
				param |= 1 << 2;

			g_pMenu->ShowVGUIMenu( menuType, param, 0 );
			return;
		}
		case MENU_CLASS_T:
		case MENU_CLASS_CT:
			g_pMenu->ShowVGUIMenu( menuType, gHUD.GetGameType() == GAME_CZERO, haveCancel );
			return;
		case MENU_BUY:
		case MENU_BUY_PISTOL:
		case MENU_BUY_SHOTGUN:
		case MENU_BUY_RIFLE:
		case MENU_BUY_SUBMACHINEGUN:
		case MENU_BUY_MACHINEGUN:
		case MENU_BUY_ITEM:
			g_pMenu->ShowVGUIMenu( menuType, gHUD.GetGameType() == GAME_CZERO, team );
			return;
		}
	}

	const char *szCmd;

	switch(menuType)
	{
	case MENU_TEAM:
		szCmd = "exec touch/chooseteam.cfg";
		break;
	case MENU_CLASS_T:
		szCmd = "exec touch/chooseteam_tr.cfg";
		break;
	case MENU_CLASS_CT:
		szCmd = "exec touch/chooseteam_ct.cfg";
		break;
	case MENU_BUY:
		szCmd = "exec touch/buy.cfg";
		break;
	case MENU_BUY_PISTOL:
		if( g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber == TEAM_TERRORIST )
			szCmd = "exec touch/buy_pistol_t.cfg";
		else szCmd = "exec touch/buy_pistol_ct.cfg";
		break;
	case MENU_BUY_SHOTGUN:
		if( g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber == TEAM_TERRORIST )
			szCmd = "exec touch/buy_shotgun_t.cfg";
		else szCmd = "exec touch/buy_shotgun_ct.cfg";
		break;
	case MENU_BUY_RIFLE:
		if( g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber == TEAM_TERRORIST )
			szCmd = "exec touch/buy_rifle_t.cfg";
		else szCmd ="exec touch/buy_rifle_ct.cfg";
		break;
	case MENU_BUY_SUBMACHINEGUN:
		if( g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber == TEAM_TERRORIST )
			szCmd = "exec touch/buy_submachinegun_t.cfg";
		else szCmd = "exec touch/buy_submachinegun_ct.cfg";
		break;
	case MENU_BUY_MACHINEGUN:
		if( g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber == TEAM_TERRORIST )
			szCmd = "exec touch/buy_machinegun_t.cfg";
		else szCmd = "exec touch/buy_machinegun_ct.cfg";
		break;
	case MENU_BUY_ITEM:
		if( g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber == TEAM_TERRORIST )
			szCmd = "exec touch/buy_item_t.cfg";
		else szCmd = "exec touch/buy_item_ct.cfg";
		break;
	case MENU_RADIOA:
		szCmd = "exec touch/radioa.cfg";
		break;
	case MENU_RADIOB:
		szCmd = "exec touch/radiob.cfg";
		break;
	case MENU_RADIOC:
		szCmd = "exec touch/radioc.cfg";
		break;
	case MENU_RADIOSELECTOR:
		szCmd = "exec touch/radioselector.cfg";
		break;
	case MENU_BUY_CSDM:
		szCmd = "exec touch/custom/dm_menu.cfg";
		break;
	case MENU_NUMERICAL_MENU:
#ifdef __ANDROID__
		szCmd = "exec touch/numerical_menu.cfg";
		break;
#else
		return;
#endif
	default:
		UserCmd_OldStyleMenuClose();
		return;
	}

	m_fMenuDisplayed = 1;
	ClientCmd(szCmd);
}

void CHudMenu::UserCmd_ShowVGUIMenu()
{
	if( gEngfuncs.Cmd_Argc() < 2 )
	{
		ConsolePrint("usage: showvguimenu <menuType>\n");
		return;
	}

	int menuType = atoi(gEngfuncs.Cmd_Argv(1));
	ShowVGUIMenu(menuType);
}
