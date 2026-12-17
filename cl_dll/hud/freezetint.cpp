#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"

#define TINT_FADE_TIME 1.0f

DECLARE_MESSAGE(m_FreezeTint, FreezeTint)

int CHudFreezeTint::Init()
{
	HOOK_MESSAGE(FreezeTint);
	m_pEnable = CVAR_CREATE("cl_freezetint", "1", FCVAR_ARCHIVE);
	m_pAlpha = CVAR_CREATE("cl_freezetint_alpha", "80", FCVAR_ARCHIVE);
	m_flEndTime = 0.0f;
	m_iFlags = HUD_DRAW;
	gHUD.AddHudElem(this);
	return 1;
}

int CHudFreezeTint::VidInit()
{
	m_flEndTime = 0.0f;
	return 1;
}

void CHudFreezeTint::InitHUDData()
{
	m_flEndTime = 0.0f;
}

int CHudFreezeTint::MsgFunc_FreezeTint(const char *pszName, int iSize, void *pbuf)
{
	BufferReader reader(pszName, pbuf, iSize);
	int iSeconds = reader.ReadByte();

	if (iSeconds > 0)
		m_flEndTime = gHUD.m_flTime + iSeconds;
	else if (m_flEndTime > gHUD.m_flTime)
		m_flEndTime = gHUD.m_flTime; // freeze selesai, mulai fade

	return 1;
}

int CHudFreezeTint::Draw(float flTime)
{
	if (!m_pEnable->value || m_flEndTime <= 0.0f)
		return 1;

	float flFade = 1.0f;
	if (flTime > m_flEndTime)
		flFade = 1.0f - (flTime - m_flEndTime) / TINT_FADE_TIME;

	if (flFade <= 0.0f)
	{
		m_flEndTime = 0.0f;
		return 1;
	}

	int a = (int)(m_pAlpha->value * flFade);
	a = a < 0 ? 0 : (a > 255 ? 255 : a);

	FillRGBABlend(0, 0, ScreenWidth, ScreenHeight, 0, 0, 140, a);
	return 1;
}