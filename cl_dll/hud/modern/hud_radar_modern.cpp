
#include "hud.h"

#include "cl_util.h"
#include "parsemsg.h"
#include "com_model.h"
#include <triangleapi.h>
#include <cl_entity.h>
#include <ref_params.h>
#include "gamemode/mods_const.h"
#include "hud_radar_modern.h"
#include "draw_util.h"
#include "pm_shared.h"

#include <string>

#if 1
#define USE_HOSTAGEENTITY
#endif

#ifndef M_PI
#define M_PI		3.14159265358979323846	// matches value in gcc v2 math.h
#endif

#define RADAR_SEG 96
#define RADAR_MAXVERT (RADAR_SEG + 8)

extern vec3_t v_origin, v_angles;

struct RadarVert { float x, y, u, v; };

// potong quad peta terhadap poligon cembung (96 sisi = lingkaran, 4 sisi = persegi)
static int ClipRadar(RadarVert *poly, int count, float c, float limit, int sides, float offset)
{
	RadarVert tmp[RADAR_MAXVERT];

	for (int k = 0; k < sides && count > 0; k++)
	{
		float ang = (k + offset) * 2.0f * M_PI / sides;
		float nx = cos(ang), ny = sin(ang);
		int n = 0;

		for (int i = 0; i < count; i++)
		{
			RadarVert a = poly[i], b = poly[(i + 1) % count];
			float da = (a.x - c) * nx + (a.y - c) * ny - limit;
			float db = (b.x - c) * nx + (b.y - c) * ny - limit;

			if (da <= 0 && n < RADAR_MAXVERT)
				tmp[n++] = a;

			if ((da <= 0) != (db <= 0) && n < RADAR_MAXVERT)
			{
				float t = da / (da - db);
				tmp[n++] = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
					a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t };
			}
		}

		count = n;
		memcpy(poly, tmp, n * sizeof(RadarVert));
	}
	return count;
}

// NanoGL hanya menggambar 1 quad per Begin/End, jadi semua bentuk polos pakai TRI_TRIANGLES
static void RadarPoint(float cx, float cy, float r, float ang, int cr, int cg, int cb, int ca)
{
	gEngfuncs.pTriAPI->Color4ub(cr, cg, cb, ca);
	gEngfuncs.pTriAPI->Vertex3f(cx + cos(ang) * r, cy + sin(ang) * r, 0);
}

// ring/sektor dengan alpha berbeda di radius dalam (a0) dan luar (a1)
static void RadarArc(float cx, float cy, float r0, float r1, float from, float to, int seg,
	int r, int g, int b, int a0, int a1)
{
	gEngfuncs.pTriAPI->Begin(TRI_TRIANGLES);
	for (int i = 0; i < seg; i++)
	{
		float s = from + (to - from) * i / seg;
		float e = from + (to - from) * (i + 1) / seg;

		RadarPoint(cx, cy, r0, s, r, g, b, a0);
		RadarPoint(cx, cy, r1, s, r, g, b, a1);
		RadarPoint(cx, cy, r1, e, r, g, b, a1);

		if (r0 > 0)
		{
			RadarPoint(cx, cy, r0, s, r, g, b, a0);
			RadarPoint(cx, cy, r1, e, r, g, b, a1);
			RadarPoint(cx, cy, r0, e, r, g, b, a0);
		}
	}
	gEngfuncs.pTriAPI->End();
}

// lingkaran penuh dengan tepi halus
static void RadarDisc(float cx, float cy, float radius, float soft, int r, int g, int b, int a)
{
	RadarArc(cx, cy, 0, radius - soft, 0, 2 * M_PI, RADAR_SEG, r, g, b, a, a);
	RadarArc(cx, cy, radius - soft, radius, 0, 2 * M_PI, RADAR_SEG, r, g, b, a, 0);
}

// cincin dengan tepi memudar halus (kurva smoothstep di kedua sisi)
static void RadarSoftRing(float cx, float cy, float rc, float core, float soft, int r, int g, int b, int a)
{
	const int STEPS = 4;
	float rad[2 * STEPS];
	int alp[2 * STEPS];

	for (int k = 0; k < STEPS; k++)
	{
		float t = (float)k / (STEPS - 1);
		float s = t * t * (3.0f - 2.0f * t);

		rad[k] = rc - core - soft + soft * t;                  // sisi dalam
		alp[k] = (int)(a * s);
		rad[2 * STEPS - 1 - k] = rc + core + soft - soft * t;  // sisi luar
		alp[2 * STEPS - 1 - k] = (int)(a * s);
	}

	for (int k = 0; k < 2 * STEPS - 1; k++)
		RadarArc(cx, cy, rad[k], rad[k + 1], 0, 2 * M_PI, RADAR_SEG, r, g, b, alp[k], alp[k + 1]);
}

static void RadarBox(float x0, float y0, float x1, float y1, int r, int g, int b, int a)
{
	gEngfuncs.pTriAPI->Color4ub(r, g, b, a);
	gEngfuncs.pTriAPI->Begin(TRI_TRIANGLES);
	gEngfuncs.pTriAPI->Vertex3f(x0, y0, 0);
	gEngfuncs.pTriAPI->Vertex3f(x1, y0, 0);
	gEngfuncs.pTriAPI->Vertex3f(x1, y1, 0);
	gEngfuncs.pTriAPI->Vertex3f(x0, y0, 0);
	gEngfuncs.pTriAPI->Vertex3f(x1, y1, 0);
	gEngfuncs.pTriAPI->Vertex3f(x0, y1, 0);
	gEngfuncs.pTriAPI->End();
}

CHudRadarModern::CHudRadarModern(void) : m_OverviewData()
{
	m_bCanRenderMapSprite = false;
	m_iLastWide = 0;

	m_bCanRenderMapSprite = false;
	m_iLastWide = 0;

	cl_newradar_size = CVAR_CREATE("cl_newradar_size", "0.175", FCVAR_ARCHIVE);
	cl_newradar_r = CVAR_CREATE("cl_newradar_r", "1", FCVAR_ARCHIVE);
	cl_newradar_g = CVAR_CREATE("cl_newradar_g", "1", FCVAR_ARCHIVE);
	cl_newradar_b = CVAR_CREATE("cl_newradar_b", "1", FCVAR_ARCHIVE);
	cl_newradar_a = CVAR_CREATE("cl_newradar_a", "0.75", FCVAR_ARCHIVE);
	cl_newradar_x = CVAR_CREATE("cl_newradar_x", "8", FCVAR_ARCHIVE);
	cl_newradar_y = CVAR_CREATE("cl_newradar_y", "8", FCVAR_ARCHIVE);
	cl_newradar_dot = CVAR_CREATE("cl_newradar_dot", "4", FCVAR_ARCHIVE);
	cl_specradar_x = CVAR_CREATE("cl_specradar_x", "16", FCVAR_ARCHIVE);
	cl_specradar_y = CVAR_CREATE("cl_specradar_y", "16", FCVAR_ARCHIVE);

}

int CHudRadarModern::VidInit(void)
{
	m_iWhiteTex = g_iXash ? gRenderAPI.GL_LoadTexture("*white", NULL, 0, 0) : 0;
	m_hsprPlayer = SPR_Load("sprites/iplayer.spr");
	m_hsprPlayerBlue = SPR_Load("sprites/iplayerblue.spr");
	m_hsprPlayerRed = SPR_Load("sprites/iplayerred.spr");
	m_hsprPlayerDead = SPR_Load("sprites/iplayerdead.spr");
	m_hsprPlayerC4 = SPR_Load("sprites/iplayerc4.spr");
	m_hsprPlayerVIP = SPR_Load("sprites/iplayervip.spr");
	m_hsprBackPack = SPR_Load("sprites/ibackpack.spr");
	m_hsprCamera = SPR_Load("sprites/camera.spr");
	m_hsprRadio = SPR_Load("sprites/iradio.spr");
	m_hsprC4 = SPR_Load("sprites/ic4.spr");
	m_hsprHostage = SPR_Load("sprites/ihostage.spr");

	m_HUD_radar = gHUD.GetSpriteIndex("radar");
	m_HUD_radaropaque = gHUD.GetSpriteIndex("radaropaque");

	m_hRadarSupplybox.SetSpriteByName("radar_item");

	m_hrad = &gHUD.GetSpriteRect(m_HUD_radar);
	m_hradopaque = &gHUD.GetSpriteRect(m_HUD_radaropaque);

	m_hrad->left = 0;
	m_hrad->top = 0;
	m_hrad->right = 128;
	m_hrad->bottom = 128;

	m_hradopaque->left = 0;
	m_hradopaque->top = 0;
	m_hradopaque->right = 128;
	m_hradopaque->bottom = 128;

	m_hRadar = gHUD.GetSprite(m_HUD_radar);
	m_hRadaropaque = gHUD.GetSprite(m_HUD_radaropaque);
	return 1;
}

void CHudRadarModern::Reset(void)
{
	for (int i = 1; i <= MAX_HOSTAGES; i++)
		m_pHostages[i] = NULL;

	if (strcmp(m_OverviewData.map, gEngfuncs.pfnGetLevelName()))
	{
		// update level overview if level changed
		std::string map = gEngfuncs.pfnGetLevelName();
		map.erase(map.rfind('.'));
		map.erase(0, map.find_last_of("/\\") + 1);
		LoadOverviewInfo((std::string("overviews/") + std::move(map) + ".txt").c_str(), &m_OverviewData);
		LoadMapSprites();
	}

}

void CHudRadarModern::Think(void)
{

}

void CHudRadarModern::LoadMapSprites(void)
{
	// right now only support for one map layer
	if (m_OverviewData.image[0])
	{
		m_MapSprite = gEngfuncs.LoadMapSprite(m_OverviewData.image);
	}
	else
		m_MapSprite = NULL; // the standard "unknown map" sprite will be used instead
}

bool CHudRadarModern::LoadOverviewInfo(const char* fileName, overview_t* data)
{
	char* buffer = (char*)gEngfuncs.COM_LoadFile((char*)fileName, 5, nullptr);
	if (!buffer) {
		return false;
	}
	char* parsePos = buffer;
	char token[128];
	bool parseSuccess = false;
	while (true) {
		parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
		if (!parsePos) {
			break;
		}
		if (!stricmp(token, "global")) {
			parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
			if (!parsePos) {
				goto error;
			}
			if (strcmp(token, "{")) {
				goto error;
			}
			while (true) {
				parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
				if (!parsePos) {
					goto error;
				}
				if (!stricmp(token, "zoom")) {
					parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
					data->zoom = atof(token);
				}
				else if (!stricmp(token, "origin")) {
					parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
					data->originX = atof(token);
					parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
					data->originY = atof(token);
					parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
				}
				else if (!stricmp(token, "rotated")) {
					parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
					data->rotated = atoi(token) != 0;
				}
				else if (!stricmp(token, "}")) {
					break;
				}
				else {
					goto error;
				}
			}
		}
		else if (!stricmp(token, "layer")) {
			parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
			if (!parsePos) {
				goto error;
			}
			if (strcmp(token, "{")) {
				goto error;
			}
			while (true) {
				parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
				if (!stricmp(token, "image")) {
					parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
					strcpy(data->image, token);
				}
				else if (!stricmp(token, "height")) {
					parsePos = gEngfuncs.COM_ParseFile(parsePos, token);
				}
				else if (!stricmp(token, "}")) {
					break;
				}
				else {
					goto error;
				}
			}
		}
		else {
			goto error;
		}
	}
	parseSuccess = true;
error:
	if (buffer) {
		gEngfuncs.COM_FreeFile(buffer);
	}

	strncpy(data->map, gEngfuncs.pfnGetLevelName(), sizeof(data->map));
	return parseSuccess;
}

int CHudRadarModern::Draw(float time)
{
	if (!m_MapSprite)
		return 0;

	if (!gHUD.m_pCvarDraw->value)
		return 0;

	if (gHUD.m_iIntermission || gEngfuncs.IsSpectateOnly())
		return 0;

	const bool spec = g_iUser1 != 0;
	const bool playing = g_iTeamNumber == TEAM_CT || g_iTeamNumber == TEAM_TERRORIST;
	const int idx = gEngfuncs.GetLocalPlayer()->index;

	// mode peta penuh sudah punya tampilan sendiri
	if (g_iUser1 == OBS_MAP_FREE || g_iUser1 == OBS_MAP_CHASE)
		return 0;

	if (!spec && ((gHUD.m_iHideHUDDisplay & HIDEHUD_HEALTH) || gHUD.m_fPlayerDead
		|| !playing || g_PlayerExtraInfo[idx].dead))
		return 0;

	m_bSquare = spec;
	m_flMarginX = spec ? cl_specradar_x->value : cl_newradar_x->value;
	m_flMarginY = spec ? cl_specradar_y->value : cl_newradar_y->value;
	m_vCenter[0] = spec ? v_origin[0] : gHUD.m_vecOrigin[0];
	m_vCenter[1] = spec ? v_origin[1] : gHUD.m_vecOrigin[1];
	m_flViewYaw = spec ? v_angles[1] : gHUD.m_vecAngles[1];

#ifdef USE_HOSTAGEENTITY
	if (gHUD.m_flTime > m_flNextBuild)
	{
		BuildHostageList();
		m_flNextBuild = gHUD.m_flTime + 1.0;
	}
#endif

	const int wide = cl_newradar_size->value * ScreenWidth * gHUD.m_flScale;
	const float ox = m_flMarginX * gHUD.m_flScale;
	const float oy = m_flMarginY * gHUD.m_flScale;
	const float c = wide * 0.5f, radius = wide * 0.5f;
	const float cx = ox + c, cy = oy + c;

	const float px1 = gHUD.m_flScale; // 1 satuan HUD dalam pixel

	// latar gelap
	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	gEngfuncs.pTriAPI->RenderMode(kRenderTransTexture);
	gRenderAPI.GL_Bind(0, m_iWhiteTex);
	if (m_bSquare)
		RadarBox(ox, oy, ox + wide, oy + wide, 10, 14, 18, 100);
	else
		RadarDisc(cx, cy, radius, 1.5f * px1, 10, 14, 18, 100);

	// peta
	{
		int i = sqrt(float(m_MapSprite->numframes / 12));
		int xTiles = i * 4, yTiles = i * 3, frame = 0;

		float angles = (m_flViewYaw + 90.0) * (M_PI / 180.0);
		float xs = gHUD.m_Spectator.m_OverviewData.origin[0];
		float ys = gHUD.m_Spectator.m_OverviewData.origin[1];
		float k = gHUD.m_Spectator.m_OverviewData.zoom / 1024.0f;
		float xTemp, yTemp;

		if (m_OverviewData.rotated)
		{
			angles -= M_PI / 2.0;
			xTemp = 3 + k * ys - k * m_vCenter[1];
			yTemp = -(-4 + k * xs - k * m_vCenter[0]);
		}
		else
		{
			xTemp = 3 + k * xs - k * m_vCenter[0];
			yTemp = 4 + k * ys - k * m_vCenter[1];
		}

		float xStep = (2 * 4096.0f / 10.0f) / xTiles;
		float yStep = -(2 * 4096.0f / (10.0f * 4.0f / 3.0f)) / yTiles;
		float ux = cos(angles + M_PI / 2) * yStep, uy = sin(angles + M_PI / 2) * yStep;
		float rx = cos(angles) * xStep, ry = sin(angles) * xStep;
		float xOut = c - xTemp * rx - yTemp * ux;
		float yOut = c - xTemp * ry - yTemp * uy;

		gEngfuncs.pTriAPI->Color4f(cl_newradar_r->value, cl_newradar_g->value, cl_newradar_b->value, cl_newradar_a->value);

		for (int ix = 0; ix < yTiles; ix++)
		{
			for (int iy = 0; iy < xTiles && frame < m_MapSprite->numframes; iy++, frame++)
			{
				float x = xOut + ix * rx + iy * ux;
				float y = yOut + ix * ry + iy * uy;

				RadarVert poly[RADAR_MAXVERT] = {
					{ x, y, 0, 0 },
					{ x + rx, y + ry, 0, 1 },
					{ x + rx + ux, y + ry + uy, 1, 1 },
					{ x + ux, y + uy, 1, 0 } };

				int n = m_bSquare
					? ClipRadar(poly, 4, c, radius, 4, 0.0f)
					: ClipRadar(poly, 4, c, (radius - px1) * cos(M_PI / RADAR_SEG), RADAR_SEG, 0.5f);
				if (n < 3)
					continue;

				gEngfuncs.pTriAPI->SpriteTexture(m_MapSprite, frame);
				gEngfuncs.pTriAPI->Begin(TRI_TRIANGLE_FAN);
				for (int v = 0; v < n; v++)
				{
					gEngfuncs.pTriAPI->TexCoord2f(poly[v].u, poly[v].v);
					gEngfuncs.pTriAPI->Vertex3f(ox + poly[v].x, oy + poly[v].y, 0);
				}
				gEngfuncs.pTriAPI->End();
			}
		}
	}

	// kerucut pandang (memudar ke ujung) dan outline putih
	gEngfuncs.pTriAPI->RenderMode(kRenderTransTexture);
	gRenderAPI.GL_Bind(0, m_iWhiteTex);
	const float dot = cl_newradar_dot->value * px1; // jari-jari titik pemain (pixel)
	//RadarArc(cx, cy, dot, radius * 0.6f, -M_PI * 0.5f - 0.62f, -M_PI * 0.5f + 0.62f, 20, 255, 235, 120, 190, 0);

	const float line = 1.5f * px1;
	if (m_bSquare)
	{
		RadarBox(ox, oy, ox + wide, oy + line, 255, 255, 255, 150);
		RadarBox(ox, oy + wide - line, ox + wide, oy + wide, 255, 255, 255, 150);
		RadarBox(ox, oy + line, ox + line, oy + wide - line, 255, 255, 255, 150);
		RadarBox(ox + wide - line, oy + line, ox + wide, oy + wide - line, 255, 255, 255, 150);
	}
	else
	{
		// pudar - padat - pudar supaya tepinya halus
		RadarSoftRing(cx, cy, radius - px1, 0.8f * px1, 1.5f * px1, 255, 255, 255, 150);
	}

	// titik pemain kuning di tengah
	RadarDisc(cx, cy, dot + px1, px1, 0, 0, 0, 200);
	RadarDisc(cx, cy, dot, px1, 255, 215, 0, 255);

	// nama lokasi di bawah radar
	if (!m_bSquare && g_PlayerExtraInfo[idx].location[0])
	{
		int len, h;
		gEngfuncs.pfnDrawConsoleStringLen(g_PlayerExtraInfo[idx].location, &len, &h);
		DrawUtils::DrawConsoleString(cx / gHUD.m_flScale - len / 2, (oy + wide) / gHUD.m_flScale + 2,
			g_PlayerExtraInfo[idx].location);
	}

	gEngfuncs.pTriAPI->RenderMode(kRenderTransAlpha);

	float flTime = gHUD.m_flTime;

	char szTeamName[MAX_TEAM_NAME];
	strcpy(szTeamName, g_PlayerExtraInfo[idx].teamname);

	for (int i = 0; i < MAX_CLIENTS + 1; i++)
	{
		if (i != 32 && (!g_PlayerInfoList[i].name || !g_PlayerInfoList[i].name[0]))
			continue;

		// spectator murni melihat kedua tim, pemain yang mati hanya timnya sendiri
		const bool allTeams = !playing && i != 32;
		if ((!allTeams && strcmp(szTeamName, g_PlayerExtraInfo[i].teamname)) || g_PlayerExtraInfo[i].dead)
			continue;

		if (spec && g_iUser1 == OBS_IN_EYE && i == g_iUser2)
			continue; // sudah diwakili titik tengah

		int r, g, b;
		HSPRITE hspr = 0;
		HSPRITE hspr2 = 0;
		int scale = 8;
		float scale2 = 0.75;

		if (i == idx)
		{
		}
		else if (allTeams)
		{
			r = g = b = 255;
			if (g_PlayerExtraInfo[i].teamnumber == TEAM_TERRORIST)
				hspr = g_PlayerExtraInfo[i].has_c4 ? m_hsprPlayerC4 : m_hsprPlayerRed;
			else if (g_PlayerExtraInfo[i].teamnumber == TEAM_CT)
				hspr = m_hsprPlayerBlue;
		}
		else
		{
			if (g_PlayerExtraInfo[i].teamnumber == g_iTeamNumber)
			{
				if (g_iTeamNumber == TEAM_TERRORIST)
				{
					r = 255;
					g = 255;
					b = 255;
					hspr = m_hsprPlayerRed;

					if (g_PlayerExtraInfo[i].has_c4)
						hspr = m_hsprPlayerC4;
				}
				else if (g_iTeamNumber == TEAM_CT)
				{
					r = 255;
					g = 255;
					b = 255;
					hspr = m_hsprPlayerBlue;

					if (g_PlayerExtraInfo[i].vip)
						hspr = m_hsprPlayerVIP;
				}
			}
		}

		int rx, ry;
		float yaw = 0;

		if (i != 32)
		{
			if (hspr == 0)
				continue;

			cl_entity_t *ent = gEngfuncs.GetEntityByIndex(i);
			vec3_t *origin;
			bool valid;

			if (!IsValidEntity(ent))
			{
				// posisi musuh di luar jangkauan tidak dikirim server
				if (allTeams)
					continue;

				valid = false;
				origin = &g_PlayerExtraInfo[i].origin;
			}
			else
			{
				valid = true;
				origin = &ent->origin;
			}

			if (!CalcPoint(*origin, rx, ry, scale))
			{
				if (valid)
					yaw = m_flViewYaw - ent->angles[1];
			}

			DrawSprite(rx, ry, hspr, yaw, scale, r, g, b, 255);

			if (hspr2 != 0)
				DrawSprite(rx, ry, hspr2, yaw, scale * scale2, r, g, b, 255);
		}

		if (g_PlayerExtraInfo[i].radarflashtime != -1.0 && flTime > g_PlayerExtraInfo[i].radarflashtime && g_PlayerExtraInfo[i].radarflashes > 0)
		{
			g_PlayerExtraInfo[i].radarflashtime = flTime + g_PlayerExtraInfo[i].radarflashtimedelta;
			g_PlayerExtraInfo[i].radarflashes--;
			g_PlayerExtraInfo[i].nextflash = !g_PlayerExtraInfo[i].nextflash;
		}

		if (g_PlayerExtraInfo[i].nextflash == true && g_PlayerExtraInfo[i].radarflashes > 0)
		{
			if (i == 32)
			{
				if (g_iTeamNumber == TEAM_TERRORIST)
				{
					r = 255;
					g = 255;
					b = 255;
					hspr = m_hsprBackPack;
					scale = scale * 1.5;

					if (g_PlayerExtraInfo[i].playerclass == 1)
						hspr = m_hsprC4;

					CalcPoint(g_PlayerExtraInfo[i].origin, rx, ry, scale);
					DrawSprite(rx, ry, hspr, yaw, scale, r, g, b, 255);
				}
			}
			else
			{
				r = 255;
				g = 255;
				b = 255;
				hspr = m_hsprRadio;

				cl_entity_t *ent = gEngfuncs.GetEntityByIndex(i);
				vec3_t *origin;
				bool valid;

				if (!IsValidEntity(ent))
				{
					valid = false;
					origin = &g_PlayerExtraInfo[i].origin;
				}
				else
				{
					valid = true;
					origin = &ent->origin;
				}

				if (!CalcPoint(*origin, rx, ry, scale))
				{
					if (valid)
						yaw = m_flViewYaw - ent->angles[1];
				}

				DrawSprite(rx, ry, hspr, yaw, scale, r, g, b, 255);
			}
		}
	}

	
	if (gHUD.m_iModRunning == MOD_ZB2 || gHUD.m_iModRunning == MOD_ZB3)
	{
		if (g_PlayerExtraInfo[gHUD.m_Scoreboard.m_iPlayerNum].teamnumber == TEAM_CT)
		{
			for (int i = 0; i < MAX_HOSTAGES; i++)
			{
				if (g_HostageInfo[i].dead)
					continue;

				HSPRITE hspr = m_hRadarSupplybox.spr;
				int scale = 8;
				int rx, ry;
				float yaw = 0;

				cl_entity_t* ent = m_pHostages[i];
				vec3_t* origin;
				bool valid;

				if (!IsValidEntity(ent))
				{
					valid = false;
					origin = &g_HostageInfo[i].origin;
				}
				else
				{
					valid = true;
					origin = &ent->origin;
				}

				if (!CalcPoint(*origin, rx, ry, scale))
				{
					if (valid)
						yaw = m_flViewYaw - ent->angles[1];
				}
				//DrawSprite(rx, ry, hspr, yaw, scale, 200, 200, 200, 255);
				SPR_Set(hspr, 133, 247, 255);
				SPR_DrawAdditive(0, rx / gHUD.m_flScale + m_flMarginX,
					ry / gHUD.m_flScale + m_flMarginY, &m_hRadarSupplybox.rect);
			}
		}
	}
	else
	{
		for (int i = 0; i <= MAX_HOSTAGES; i++)
		{
			if ((g_HostageInfo[i].dead) || (g_HostageInfo[i].radarflashtime == -1))
				continue;

			int r, g, b;
			HSPRITE hspr = 0;
			int scale = 8;
			int rx, ry;
			float yaw = 0;

			if (g_HostageInfo[i].radarflashtime != -1.0 && flTime > g_HostageInfo[i].radarflashtime && g_HostageInfo[i].radarflashes > 0)
			{
				g_HostageInfo[i].radarflashtime = flTime + g_PlayerExtraInfo[i].radarflashtimedelta;
				g_HostageInfo[i].radarflashes--;
				g_HostageInfo[i].nextflash = !g_HostageInfo[i].nextflash;
			}

			if (g_HostageInfo[i].nextflash && g_HostageInfo[i].radarflashes > 0)
			{
				r = 255;
				g = 255;
				b = 255;
				hspr = m_hsprHostage;

				if (g_HostageInfo[i].dead)
				{
					r = 255;
					g = 255;
					b = 255;
				}

				cl_entity_t* ent = m_pHostages[i];
				vec3_t* origin;
				bool valid;

				if (!IsValidEntity(ent))
				{
					valid = false;
					origin = &g_HostageInfo[i].origin;
				}
				else
				{
					valid = true;
					origin = &ent->origin;
				}

				if (!CalcPoint(*origin, rx, ry, scale))
				{
					if (valid)
						yaw = m_flViewYaw - ent->angles[1];
				}

				DrawSprite(rx, ry, hspr, yaw, scale, r, g, b, 255);
			}
		}
	}
	

	gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
	return 1;
}

void CHudRadarModern::InitHUDData()
{
	Reset();
}

void CHudRadarModern::BuildHostageList(void)
{
	int index = 1;

	for (int i = 1; ; i++)
	{
		cl_entity_t *entity = gEngfuncs.GetEntityByIndex(i);

		if (!entity)
			break;

		model_t *model = entity->model;

		if (model)
		{
			if (model->name[0] == '*')
				continue;

			if (!strcmp(model->name, "models/hostage.mdl"))
			{
				m_pHostages[index] = entity;
				index++;
			}
		}
	}

	for (int i = index; i <= MAX_HOSTAGES; i++)
		m_pHostages[i] = NULL;
}

bool CHudRadarModern::IsValidEntity(cl_entity_s *pEntity)
{
	if (pEntity && pEntity->model && pEntity->model->name[0] && !(pEntity->curstate.messagenum < gEngfuncs.GetLocalPlayer()->curstate.messagenum))
		return true;

	return false;
}

#ifdef _MSC_VER
#pragma optimize("", off)
#endif

bool CHudRadarModern::CalcPoint(float *origin, int &screenX, int &screenY, int &scale)
{
	int wide, tall;
	tall = wide = cl_newradar_size->value * ScreenWidth * gHUD.m_flScale;

	float dx = origin[0] - m_vCenter[0];
	float dy = origin[1] - m_vCenter[1];

	float yaw = m_flViewYaw * (M_PI / 180.0);

	float yawSin = sin(yaw);
	float yawCos = cos(yaw);

	float x = dx * yawSin - dy * yawCos;
	float y = dx * (-yawCos) - dy * yawSin;

	float px = (x / 10.0f) * m_OverviewData.zoom;
	float py = (y / 10.0f) * m_OverviewData.zoom;
	float dist = m_bSquare
		? (fabs(px) > fabs(py) ? fabs(px) : fabs(py))
		: sqrt(px * px + py * py);
	float limit = wide * 0.5f - scale - 2;
	bool clamped = dist > limit;

	if (clamped)
	{
		px *= limit / dist;
		py *= limit / dist;
		scale = scale / 1.2f;
	}

	screenX = wide / 2 + px;
	screenY = tall / 2 + py;
	return clamped;
}

#ifdef _MSC_VER
#pragma optimize("", on)
#endif

void CHudRadarModern::DrawSprite(int x, int y, HSPRITE hspr, float yaw, int scale, int r, int g, int b, int a)
{
	if (hspr == 0)
	{
		gEngfuncs.pfnFillRGBA(x - 10, y - 10, 20, 20, r, g, b, a);
		return;
	}

	int wide, tall;
	tall = wide = cl_newradar_size->value * ScreenWidth * gHUD.m_flScale;
	if (x < 0 || x > wide || y < 0 || y > tall)
		return;

	x += m_flMarginX * gHUD.m_flScale;
	y += m_flMarginY * gHUD.m_flScale;

	gEngfuncs.pTriAPI->CullFace(TRI_NONE);
	gEngfuncs.pTriAPI->Color4ub(r, g, b, a);

	struct model_s *model = (struct model_s *)gEngfuncs.GetSpritePointer(hspr);
	gEngfuncs.pTriAPI->SpriteTexture(model, 0);

	vec3_t forward, right, sub;
	sub[0] = sub[2] = 0;
	sub[1] = yaw - 90.0;

	gEngfuncs.pfnAngleVectors(sub, forward, right, NULL);

	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	gEngfuncs.pTriAPI->TexCoord2f(1, 0);
	gEngfuncs.pTriAPI->Vertex3f(x + right.x * scale + forward.x * scale, y + right.y * scale + forward.y * scale, 0);
	gEngfuncs.pTriAPI->TexCoord2f(0, 0);
	gEngfuncs.pTriAPI->Vertex3f(x + right.x * scale + forward.x * -scale, y + right.y * scale + forward.y * -scale, 0);
	gEngfuncs.pTriAPI->TexCoord2f(0, 1);
	gEngfuncs.pTriAPI->Vertex3f(x + right.x * -scale + forward.x * -scale, y + right.y * -scale + forward.y * -scale, 0);
	gEngfuncs.pTriAPI->TexCoord2f(1, 1);
	gEngfuncs.pTriAPI->Vertex3f(x + right.x * -scale + forward.x * scale, y + right.y * -scale + forward.y * scale, 0);
	gEngfuncs.pTriAPI->End();
}
