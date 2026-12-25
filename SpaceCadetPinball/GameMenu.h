#pragma once

namespace GameMenu
{
	void Style();
	void SetTitleFont(ImFont* font);
	void SetBodyFont(ImFont* font);
	void ReleaseArt();
	void Help(int tab=0, int index=-1, int stage=0);
	int GuideTopic();
	bool IsHelpOpen();
	void QuitConfirmation();
	void ConfirmClearScores();
	void Scores();
	bool ScoreShoulder(Uint8 button, bool pressed);
	bool ViewingMeditativeScores();
	void Toggle();
	bool IsOpen();
	void Controls();
	void Settings();
	void SetLanguage(const char* code);
	void SelectCabinetPaint(int preset);
	void Draw();
}
