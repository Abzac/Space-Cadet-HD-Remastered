#include "pch.h"
#include "GameMenu.h"
#include "FlightGuide.h"
#include "FlightGuideText.h"
#include "control.h"
#include "TPinballTable.h"
#include "TLight.h"
#include "TBumper.h"
#include "HdrOutput.h"
#include "winmain.h"
#include "options.h"
#include "fullscrn.h"
#include "render.h"
#include "pb.h"
#include "Sound.h"
#include "midi.h"
#include "translations.h"
#include "TTextBox.h"
#include "CabinetDisplay.h"
#include "CabinetLocale.h"
#include "CabinetMenuArt.h"

namespace
{
	enum class Page { Home, Settings, Controls, Scores, Record, ClearScores, Quit, Help, TryRules };
	Page page = Page::Home, beforeHelp=Page::Home;
	ImFont* titleFont=nullptr, *bodyFont=nullptr;
	bool helpFromGame=false, resetScroll=false;
	using Icon=cabinetMenuArt::Icon;
	bool open = false, focusNext = false, menuPausedGame = false, scoreMode = false;
	bool focusScoreTab = false;
	Uint64 paintNoticeUntil = 0;
	high_score_struct displayedScores[5]{};
	const ImVec4 gold{1.0f, .74f, .36f, 1};
	const ImVec4 muted{.67f,.72f,.8f,1};
	void go(Page next)
	{
		Sound::StopPreview();
		options::CancelBinding();
		page=next; focusNext=true; resetScroll=true;
		if (next==Page::Scores) focusScoreTab=true;
	}
	const char* paintName(int index)
	{
		switch (index) {
		case 0: return cabinetLocale::label(Ui::Low);
		case 1: return cabinetLocale::label(Ui::Medium);
		default: return cabinetLocale::label(Ui::High);
		}
	}
	void resume(bool keepPriorPause=false)
	{
		Sound::StopPreview();
		options::CancelBinding();
		open=false;
		if (menuPausedGame || !keepPriorPause) winmain::RequestResume();
		ImGui::SetWindowFocus(nullptr);
	}
	void openHome()
	{
		// Freeze game time without replacing the player's current mission text.
		menuPausedGame=winmain::PauseForMenu();
		open=true; go(Page::Home);
	}
	void primaryFocus()
	{
		if (focusNext) { ImGui::SetKeyboardFocusHere(); focusNext=false; }
	}
	float keyHeight()
	{
		const float h=ImGui::GetIO().DisplaySize.y;
		if(page==Page::Home && h<490.f) return Clamp(h*.06f,24.f,31.f);
		return Clamp(h*.067f,31.f,53.f);
	}
	bool button(const char* label, bool primary=false, float width=-1, Icon icon=Icon::None)
	{
		const float height=keyHeight();
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.f);
		const bool clicked=ImGui::Button(label,ImVec2(width,height));
		ImGui::PopStyleVar();
		const bool focused=ImGui::IsItemFocused() && !ImGui::GetCurrentContext()->NavDisableHighlight;
		const bool hot=focused || ImGui::IsItemHovered();
		const auto p=ImGui::GetItemRectMin(), q=ImGui::GetItemRectMax();
		auto dl=ImGui::GetWindowDrawList();
		const ImU32 upper=primary ? (hot?IM_COL32(255,216,155,255):IM_COL32(250,201,128,255))
			: (hot?IM_COL32(62,82,98,255):IM_COL32(42,54,70,255));
		const ImU32 lower=primary ? IM_COL32(218,146,77,255)
			: (hot?IM_COL32(36,58,73,255):IM_COL32(28,38,52,255));
		const float cut=6.f, cy=(q.y+p.y)*.5f;
		const ImVec2 outline[]={{p.x+cut,p.y},{q.x,p.y},{q.x,q.y-cut},{q.x-cut,q.y},{p.x,q.y},{p.x,p.y+cut}};
		const int first=dl->VtxBuffer.Size;
		dl->AddConvexPolyFilled(outline,6,IM_COL32_WHITE);
		ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl,first,dl->VtxBuffer.Size,p,{p.x,q.y},upper,lower);
		dl->AddPolyline(outline,6,hot?cabinetMenuArt::amber:IM_COL32(107,119,131,190),ImDrawFlags_Closed,hot?1.7f:1.f);
		dl->AddLine({p.x+7,p.y+2},{q.x-2,p.y+2},primary?IM_COL32(255,230,184,165):IM_COL32(153,163,177,52));
		const auto fg=(ImGui::GetCurrentContext()->LastItemData.InFlags & ImGuiItemFlags_Disabled) ? IM_COL32(129,140,151,255) : primary ? IM_COL32(43,31,34,255):IM_COL32(228,234,239,255);
		const float inset=icon!=Icon::None ? 37.f : 13.f;
		if (icon!=Icon::None) cabinetMenuArt::symbol(dl,icon,{p.x+19,cy},Clamp(height/40.f,.86f,1.13f),primary?fg:cabinetMenuArt::ice);
		auto font=ImGui::GetFont();
		float size=std::min(ImGui::GetFontSize(),(q.x-p.x-inset-6)/std::max(.01f,font->CalcTextSizeA(1.f,FLT_MAX,0.f,label).x));
		dl->AddText(font,size,{p.x+inset,cy-size*.5f},fg,label);
		return clicked;
	}
	void hint(const char* text)
	{
		ImGui::PushStyleColor(ImGuiCol_Text,muted);
		ImGui::PushTextWrapPos(0.f); ImGui::TextUnformatted(text); ImGui::PopTextWrapPos();
		ImGui::PopStyleColor();
	}
	void play()
	{
		bool newGame=pb::RulesChanged() || pb::game_mode==GameModes::GameOver;
		resume();
		if (newGame) winmain::new_game();
	}
	int helpTab = 0, guideIndex = 0, missionIndex = 0, rankFilter = 0, stormStep = 0;

	int activeRules() { return pb::ManualRules?2:pb::MaxisRules?1:0; }
	int readingRules=0, trialRules=0;

	const char* rulesName(int mode)
	{
		return mode==2 ? cabinetLocale::label(Ui::ManualRules) : mode==1 ? "Maxis Full Tilt!" : "Windows XP";
	}

	void saveRules(int mode)
	{
		auto& selected=options::Options.MaxisRules;
		selected=mode;
		selected.Save();
		if (ImGui::GetIO().IniFilename)
			ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
	}
	void startOtherRules()
	{
		saveRules(trialRules);
		if (CabinetNavigationController()) options::WaitForControllerRelease();
		play();
	}
	void ruleSelector()
	{
		const int selected=options::Options.MaxisRules.V;
		const bool home=page==Page::Home;
		const char* caption=cabinetLocale::label(Ui::TableRules);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(caption);
		if (home)
		{
			// Keep the picker in one row when all three translated choices fit.
			float widest=0.f;
			for (int mode=0;mode<3;++mode)
				widest=std::max(widest,ImGui::CalcTextSize(rulesName(mode)).x);
			const float needed=ImGui::GetItemRectSize().x+ImGui::GetStyle().ItemSpacing.x+
				widest+ImGui::GetFrameHeight()+2*ImGui::GetStyle().FramePadding.x+4;
			if (ImGui::GetContentRegionAvail().x>=needed) ImGui::SameLine();
		}
		ImGui::SetNextItemWidth(-1);
		if (ImGui::BeginCombo("##tableRules", rulesName(selected)))
		{
			for(int mode=0;mode<3;++mode)
			{
				if(ImGui::Selectable(rulesName(mode),selected==mode)) saveRules(mode);
				if(selected==mode) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		if (!home && options::Options.MaxisRules.V!=activeRules()) hint(cabinetLocale::label(Ui::ModeChange));
	}

	void markField(const char* zones)
	{
		const auto scale=ImGui::GetIO().DisplayFramebufferScale;
		const auto& r=render::GuideRect;
		const float sx=r.w/(1800.f*scale.x), sy=r.h/(1248.f*scale.y);
		auto* dl = ImGui::GetBackgroundDrawList();
		dl->PushClipRect({0,0},{ImGui::GetWindowPos().x,ImGui::GetIO().DisplaySize.y},true);
		const auto names = std::string(" ") + zones + " ";
		for (const auto& spot : flightGuide::regions)
		{
			if (names.find(std::string(" ")+spot.name+" ") == std::string::npos) continue;
			ImVec2 a{r.x/scale.x+(spot.x-spot.w*.5f)*sx, r.y/scale.y+(spot.y-spot.h*.5f)*sy};
			ImVec2 b{a.x+spot.w*sx,a.y+spot.h*sy};
			if(spot.angle)
			{
				const float theta=spot.angle*.01745329252f, co=cosf(theta), si=sinf(theta);
				auto corner=[&](float x,float y) {
					return ImVec2(r.x/scale.x+(spot.x+x*co-y*si)*sx,r.y/scale.y+(spot.y+x*si+y*co)*sy);
				};
				const float x=spot.w*.5f,y=spot.h*.5f;
				const ImVec2 quad[]={corner(-x,-y),corner(x,-y),corner(x,y),corner(-x,y)};
				dl->AddConvexPolyFilled(quad,4,IM_COL32(255,195,86,24));
				dl->AddPolyline(quad,4,IM_COL32(20,14,9,180),ImDrawFlags_Closed,4.f);
				dl->AddPolyline(quad,4,IM_COL32(255,203,103,248),ImDrawFlags_Closed,1.8f);
				continue;
			}
			dl->AddRectFilled(a,b,IM_COL32(255,195,86,24),6.f);
			dl->AddRect(a,b,IM_COL32(20,14,9,180),6.f,0,4.f);
			dl->AddRect(a,b,IM_COL32(255,203,103,248),6.f,0,1.8f);
		}
		dl->PopClipRect();
	}

	void subhead(const char* title)
	{
		ImGui::Spacing();
		ImGui::PushStyleColor(ImGuiCol_Text,gold);
		ImGui::TextWrapped("%s",title);
		ImGui::PopStyleColor();
	}

	template<class Label>
	void guidePicker(const char* id, int& selected, int count, Label label)
	{
		ImGui::SetNextItemWidth(-1);
		if (ImGui::BeginCombo(id,label(selected).c_str(),ImGuiComboFlags_HeightRegular))
		{
			for (int i=0;i<count;++i)
			{
				const bool active = i==selected;
				if (ImGui::Selectable(label(i).c_str(),active)) selected=i;
				if (active) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
	}

	std::string points(int n)
	{
		auto s=std::to_string(n);
		for(int i=int(s.size())-3;i>0;i-=3) s.insert(i,",");
		return s;
	}

	std::string oneLine(std::string text)
	{
		std::replace(text.begin(),text.end(),'\n',' ');
		return text;
	}
	std::string missionName(int id)
	{
		if(translations::GetCurrentLanguage()->Language==Lang::English)
			return flightGuide::missions[id-2].name;
		return oneLine(cabinetLocale::tableMessage(control::MissionRcArray[id-2]));
	}
	std::string rankGroup(int index)
	{
		if(!index) return cabinetLocale::label(Ui::AllMissions);
		auto rank=[](int i){return oneLine(cabinetLocale::tableMessage(control::RankRcArray[i]));};
		return index==1?rank(0):rank(index*2-3)+" / "+rank(index*2-2);
	}
	int slot(int rank,int target)
	{
		if(readingRules==2 && rank==4 && target<2) target=1-target;
		return flightGuide::slots[rank][target];
	}
	int missionId(int index)
	{
		return rankFilter ? slot(rankFilter-1,index) : index+2;
	}
	void tableManual(bool ft)
	{
		markField(flightGuide::parts[guideIndex]);
		ImGui::TextWrapped("%s",guideText::help(guideIndex,ft,readingRules==2).c_str());
	}
	void missionManual(bool ft)
	{
		using cabinetLocale::label;
		const bool manual=readingRules==2;
		const int id=missionId(missionIndex);
		const auto& m=flightGuide::missions[id-2];
		const int start=ft?100000:id<6?10000:id<15?20000:30000;
		const int finish=manual && id==7?1500000:m.award;
		subhead(guideText::mission(id,ft,manual).c_str());

		auto extra=ft && (id!=17 || manual)? " + "+guideText::jackpot():std::string{};
		ImGui::TextWrapped("%s  %s     %s  %s%s",label(Ui::StartAward),points(start).c_str(),label(Ui::EndAward),points(finish).c_str(),extra.c_str());
		ImGui::TextWrapped("%s   %s",label(Ui::ProgressLights),id==17 && !manual?"0 / 12":std::to_string(m.lights).c_str());
		const Ui pads[]={Ui::PadTop,Ui::PadMiddle,Ui::PadBottom,Ui::PadAll};
		for(int r=0;r<5;++r)
			for(int t=0;t<4;++t)
				if(slot(r,t)==id) ImGui::TextWrapped("%s   /   %s",rankGroup(r+1).c_str(),label(pads[t]));
		if(id==18)
		{
			const float gap=4;
			const float cell=(ImGui::GetContentRegionAvail().x-7*gap-8)/8;
			ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign,ImVec2(.5f,.5f));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(2,4));
			for(int i=0;i<8;++i)
			{
				if(i) ImGui::SameLine(0,gap);
				if(stormStep==i) ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.51f,.31f,.13f,1));
				const bool select=ImGui::Button(std::to_string(i+1).c_str(),{cell,0}) || ImGui::IsItemFocused();
				if(stormStep==i) ImGui::PopStyleColor();
				if(select) stormStep=i;
			}
			ImGui::PopStyleVar(2);
			subhead(guideText::stage(stormStep));
		}
		auto note=(id==18 && stormStep!=6)?std::string{}:guideText::note(id,ft,manual);
		if(!note.empty()) hint(note.c_str());
		markField(id==18 ? flightGuide::stages[stormStep] : m.zones);
	}

	// Read the mission controller state. The display queue may still contain
	// a previous award or a warning while the next objective is already live.
	void currentMission()
	{
		if(!pb::MainTable || pb::game_mode==GameModes::GameOver) return;
		auto component=[](const char* name){return pb::MainTable->find_component(name);};
		auto field=[&](const char* name){return component(name)->MessageField;};
		const int phase=field("lite198");
		const int count=field("lite56");

		const auto light=[&](const char* tag){return static_cast<TLight*>(component(tag))->light_on();};
		if(phase<2)
		{
			if(!phase) { hint(guideText::title(2)); markField("plunger"); }
			else if(!component("fuel_bargraph")->Message(MessageCode::TLightGroupGetOnCount,0)) { hint(oneLine(CabinetText(Msg::STRING206).Render()).c_str()); markField("fuel fuelMid fuelTop fuelspots"); }
			else if(count>=2 && count<=18 && light("lite56")) {
				hint(oneLine(CabinetText(Msg::STRING207,control::MissionRcArray[count-2]).Render()).c_str());
				markField("ramp");
			}
			else { hint(oneLine(CabinetText(Msg::STRING205).Render()).c_str()); markField("select"); }
			return;
		}
		if(phase>31 || phase==19) return;
		const int id=phase<19?phase:phase==20?10:phase==21?15:phase<=23?16:phase==24?17:18;
		const int stage=phase==18?0:phase-24;
		const char* zones=flightGuide::missions[id-2].zones;
		auto objective=guideText::mission(id,pb::MaxisRules,pb::ManualRules);
		Msg task=Msg::Max;
		switch(phase)
		{
		case 6: if(field("lite107")==15){zones="hyper flagR hypExit"; task=Msg::STRING219;} else zones="hazR"; break;
		case 7: if(static_cast<TBumper*>(component("a_bump5"))->BmpIndex){zones="hole"; task=Msg::STRING224;} else zones="rampL"; break;
		case 8: if(field("lite104")==15){zones="yellow red green"; task=Msg::STRING221;} else zones="hazL"; break;
		case 10: zones="reentry"; break;
		case 11: if(light("lite20")){zones="hyper flagR hypExit";task=Msg::STRING229;} else zones="boost"; break;
		case 15: zones="flagL flagR"; break;
		case 16: zones="yellow"; task=Msg::STRING243; break;
		case 17: zones="reboL reboR reboUL reboUR"; break;
		case 20: zones="attack remote"; task=Msg::STRING208; break;
		case 21: zones="warp"; task=Msg::STRING241; break;
		case 22: zones="red"; task=Msg::STRING244; break;
		case 23: zones="green"; task=Msg::STRING245; break;
		case 24: zones="ramp hyper flagR hypExit"; task=Msg::STRING248; break;
		}
		if(id==18)
		{
			zones=flightGuide::stages[stage];
			objective=std::to_string(stage+1)+" / 8   "+guideText::stage(stage);
		}
		if(task!=Msg::Max) objective=oneLine((task==Msg::STRING208?CabinetText(task,count):CabinetText(task)).Render());
		else
		{
			int total=0;
			switch(phase)
			{
			case 2:total=8;break;
			case 3:case 4:case 14:case 18:case 25:total=3;break;
			case 5:total=9;break;
			case 9:case 13:total=15;break;
			case 12:total=pb::ManualRules?5:3;break;
			case 15:total=75;break;
			case 17:total=25;break;
			case 26:total=5;break;
			}
			if(total) objective+="   ("+std::to_string(total-count)+" / "+std::to_string(total)+")";
		}
		markField(zones);
		const auto title=missionName(id);
		ImGui::TextWrapped("%s   ·   %s",cabinetLocale::label(Ui::CurrentMission),title.c_str());
		hint(objective.c_str());
	}

	void frameRateSelector()
	{
		auto& opt=options::Options;
		const int selected=opt.AutoFrameRate ? 0 : opt.FramesPerSecond.V;
		auto label=[](int fps) {
			if (fps) return std::to_string(fps)+" FPS";
			return std::string(cabinetLocale::label(Ui::AutoFrameRate))+" ("+
				std::to_string(winmain::DisplayFps)+" FPS)";
		};
		ImGui::TextUnformatted(cabinetLocale::label(Ui::FrameRate));
		ImGui::SetNextItemWidth(-1);
		if (!ImGui::BeginCombo("##frameRate",label(selected).c_str())) return;
		for (int fps : {0,30,60,75,90,120,144,240})
		{
			if (ImGui::Selectable(label(fps).c_str(),fps==selected))
			{
				opt.AutoFrameRate=fps==0;
				if (fps) opt.FramesPerSecond=fps;
				opt.UncappedUpdatesPerSecond=false;
				winmain::UpdateFrameRate();
				opt.AutoFrameRate.Save();
				opt.FramesPerSecond.Save();
				opt.UncappedUpdatesPerSecond.Save();
				if (ImGui::GetIO().IniFilename) ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
			}
			if (fps==selected) ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}

	void displayAndSound()
	{
		auto& opt=options::Options;
		const auto currentLanguage=cabinetLocale::find(translations::GetCurrentLanguage()->ShortName);
		ImGui::TextUnformatted(cabinetLocale::label(Ui::Language));
		ImGui::SetNextItemWidth(-1);
		if (ImGui::BeginCombo("##language",currentLanguage ? currentLanguage->name : "English"))
		{
			for (const auto& choice : cabinetLocale::choices)
			{
				const bool selected=&choice==currentLanguage;
				if (ImGui::Selectable(choice.name,selected) && !selected) GameMenu::SetLanguage(choice.code);
				if (selected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		ImGui::Spacing();
		if (ImGui::Checkbox(cabinetLocale::label(Ui::ResumeCountdown),&opt.ResumeCountdown.V))
		{
			opt.ResumeCountdown.Save();
			if (ImGui::GetIO().IniFilename) ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
		}
		ImGui::Spacing();
		int currentWidth, currentHeight;
		SDL_GetWindowSize(winmain::MainWindow,&currentWidth,&currentHeight);
		const auto widths=winmain::WindowSizes();
		char current[32]; SDL_snprintf(current,sizeof(current),"%d × %d",currentWidth,currentHeight);
		if (!pb::FullTiltMode) ruleSelector();
		ImGui::TextUnformatted(cabinetLocale::label(Ui::WindowSize));
		ImGui::SetNextItemWidth(-1);
		if (ImGui::BeginCombo("##size",current))
		{
			for (int width : widths)
			{
				const auto& t=fullscrn::resolution_array[fullscrn::GetResolution()];
				char label[58]; SDL_snprintf(label,sizeof(label),"%d × %d   (%.1f×)",width,width*t.TableHeight/t.TableWidth,float(width)/t.TableWidth);
				if (ImGui::Selectable(label,!opt.FullScreen && currentWidth==width))
				{
					if (opt.FullScreen) options::toggle(Menu1::Full_Screen);
					SDL_RestoreWindow(winmain::MainWindow); winmain::SetWindowSize(width);
				}
			}
			ImGui::EndCombo();
		}
		if (ImGui::Button(cabinetLocale::label(Ui::NextWindowSize))) winmain::CycleWindowSize();
		bool fullscreen=opt.FullScreen;
		if (ImGui::Checkbox(cabinetLocale::label(Ui::Fullscreen),&fullscreen)) options::toggle(Menu1::Full_Screen);
		frameRateSelector();
		ImGui::Checkbox(cabinetLocale::label(Ui::SmoothEdges),&opt.SmoothSilhouettes.V);
		ImGui::TextUnformatted(cabinetLocale::label(Ui::BallSize));
		ImGui::SetNextItemWidth(-1);
		if (ImGui::BeginCombo("##ballSize",(std::to_string(opt.BallSize.V)+"%").c_str())) {
			for (int percent : {100,105,110}) {
				const bool selected=opt.BallSize.V==percent;
				if (ImGui::Selectable((std::to_string(percent)+"%").c_str(),selected)) {
					opt.BallSize=percent;
					opt.BallSize.Save();
					if (ImGui::GetIO().IniFilename) ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
				}
				if (selected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		ImGui::TextUnformatted(cabinetLocale::label(Ui::Saturation));
		ImGui::SetNextItemWidth(-1);
		if (ImGui::BeginCombo("##cabinetPaint",paintName(2-opt.CabinetPaint.V))) {
			for (int i=0;i<3;++i)
				if (ImGui::Selectable(paintName(i),i==2-opt.CabinetPaint.V)) GameMenu::SelectCabinetPaint(i);
			ImGui::EndCombo();
		}
		ImGui::TextUnformatted(cabinetLocale::label(Ui::LampWear));
		ImGui::SetNextItemWidth(-1);
		ImGui::SliderInt("##lampWear",&opt.CabinetWearAmount.V,0,100,"%d%%");
#if defined(_WIN32) && defined(_MSC_VER)
		ImGui::Checkbox(cabinetLocale::label(Ui::CompatibleHDR),&opt.AutoHDR.V);
		hint(HdrOutput::Active() ? cabinetLocale::label(Ui::OutputHDR) : cabinetLocale::label(Ui::OutputSDR));
#endif
		ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
		bool sounds=opt.Sounds, music=opt.Music;
		if (ImGui::Checkbox(cabinetLocale::label(Ui::TableSounds),&sounds)) options::toggle(Menu1::Sounds);
		ImGui::SetNextItemWidth(-1);
		if (ImGui::SliderInt("##sound",&opt.SoundVolume.V,0,MIX_MAX_VOLUME)) Sound::SetVolume(opt.SoundVolume);
		ImGui::Checkbox(cabinetLocale::label(Ui::Impacts),&opt.ContactAudio.V);
		if (ImGui::Checkbox(cabinetLocale::label(Ui::Reverb),&opt.RoomAudio.V))
			Sound::SetReverb(opt.RoomAudio.V);
		ImGui::Checkbox(cabinetLocale::label(Ui::Stereo),&opt.SoundStereo.V);
		ImGui::BeginDisabled(!Sound::CanPreview());
		if (button(cabinetLocale::label(Ui::Listen))) Sound::StartPreview();
		ImGui::EndDisabled();
		Sound::UpdatePreview(SDL_GetTicks64());
		if (ImGui::Checkbox(cabinetLocale::label(Ui::Music),&music)) options::toggle(Menu1::Music);
		ImGui::SetNextItemWidth(-1);
		if (ImGui::SliderInt("##music",&opt.MusicVolume.V,0,MIX_MAX_VOLUME)) midi::SetVolume(opt.MusicVolume);
		if (music && midi::HasInstrumentChoice())
		{
			const char* names[midi::BankCount] = {cabinetLocale::label(Ui::OriginalMIDI), "GeneralUser GS",
				"Arachno", "FluidR3 GM", "TimGM6mb", "Galaxy Edition"};
			const char* labels[midi::BankCount];
			int ids[midi::BankCount], count = 0, selected = 0;
			for (int id = 0; id < midi::BankCount; ++id)
			{
				if (!midi::BankAvailable(id)) continue;
				if (id == midi::SelectedBank()) selected = count;
				ids[count] = id;
				labels[count++] = names[id];
			}
			ImGui::TextUnformatted(cabinetLocale::label(Ui::SoundBank));
			ImGui::SetNextItemWidth(-1);
			if (ImGui::Combo("##musicBank", &selected, labels, count))
				midi::SelectBank(ids[selected]);
		}
	}
	void selectScores(bool meditative)
	{
		scoreMode = meditative;
		high_score::view(meditative, displayedScores);
	}
	void scoreRows()
	{
		const float width = ImGui::GetContentRegionAvail().x;
		const float height = Clamp(ImGui::GetIO().DisplaySize.y * .064f, 31.f, 58.f);
		const float pitch = Clamp(width / 166.f, 1.5f, 2.7f);
		auto list = ImGui::GetWindowDrawList();
		for (int i = 0; i < 5; ++i)
		{
			const auto& row = displayedScores[i];
			const ImVec2 p = ImGui::GetCursorScreenPos();
			const float end = p.x + width, middle = p.y + height * .5f;
			const bool winner = i == 0 && row.Score > 0;
			list->AddRectFilled(p, {end, p.y + height}, winner ? IM_COL32(41,35,31,255) : IM_COL32(16,23,35,255), 4.f);
			if (winner) list->AddRectFilled(p, {p.x+3, p.y+height}, IM_COL32(250,187,94,255));
			char rank[4]; SDL_snprintf(rank, sizeof(rank), "%02d", i+1);
			const float textY = middle - ImGui::GetFontSize() * .5f;
			list->AddText({p.x+10, textY}, winner ? IM_COL32(250,192,115,255) : IM_COL32(133,151,176,255), rank);
			if (row.Score > 0)
			{
				const auto digits = std::to_string(row.Score);
				float nameX = p.x+std::max(42.f, ImGui::CalcTextSize("00").x+20);
				list->PushClipRect({nameX,p.y},{end-19-digits.size()*6*pitch,p.y+height},true);
				list->AddText({nameX,textY},IM_COL32(230,235,245,255),row.Name);
				list->PopClipRect();
				CabinetDisplay::DrawNumber(digits,end-10,middle,pitch,
					winner ? IM_COL32(255,204,127,255) : IM_COL32(166,192,248,255));
			}
			else
				list->AddLine({end-25,middle},{end-11,middle}, IM_COL32(77,92,111,255), 1.f);
			ImGui::Dummy({width,height});
		}
	}
	void scores()
	{
		ImGui::TextColored(gold,"%s",rulesName(activeRules()));
		if (pb::game_mode == GameModes::GameOver) {
			if (focusNext) { primaryFocus(); focusScoreTab=false; }
			if (button(cabinetLocale::label(Ui::Play),true,-1,Icon::Play)) { play(); return; }
		}
		const float tabWidth = (ImGui::GetContentRegionAvail().x-ImGui::GetStyle().ItemSpacing.x)*.5f;
		for (int i=0; i<2; ++i)
		{
			if (i) ImGui::SameLine();
			const auto label = i ? cabinetLocale::label(Ui::Meditative) : cabinetLocale::label(Ui::Classic);
			ImGui::PushStyleColor(ImGuiCol_Button, scoreMode==bool(i) ? ImVec4(.20f,.24f,.31f,1) : ImVec4(.10f,.13f,.18f,1));
			if (focusScoreTab && scoreMode==bool(i)) { ImGui::SetKeyboardFocusHere(); focusScoreTab=false; }
			if (ImGui::Button(label,{tabWidth,0}))
				selectScores(bool(i));
			ImGui::PopStyleColor();
			if (scoreMode==bool(i))
			{
				auto end = ImGui::GetItemRectMax();
				ImGui::GetWindowDrawList()->AddLine({end.x-tabWidth+1,end.y-1},{end.x-1,end.y-1},IM_COL32(251,190,109,255),2);
			}
		}
		ImGui::Spacing();
		scoreRows();
		if (auto pad = CabinetNavigationController())
		{
			const auto type = SDL_GameControllerGetType(pad);
			const bool playStation = type==SDL_CONTROLLER_TYPE_PS4 || type==SDL_CONTROLLER_TYPE_PS5 || type==SDL_CONTROLLER_TYPE_PS3;
			ImGui::TextDisabled("%s   ·   %s", playStation ? "L1 / R1" : "LB / RB", cabinetLocale::label(Ui::SwitchTab));
		}
		if (displayedScores[0].Score < 0) hint(cabinetLocale::label(Ui::FirstScore));
		else if (ImGui::SmallButton(cabinetLocale::label(Ui::ClearBoard))) GameMenu::ConfirmClearScores();
	}
	void endRecord(bool save)
	{
		high_score::finish_name(save);
		selectScores(pb::FairMode);
		go(high_score::pending() ? Page::Record : Page::Scores);
	}
	std::string binding(GameBindings action, int device)
	{
		const auto& input=options::Options.Key[~action].Inputs[device];
		if (input.Type==InputTypes::None) return "—";
		if (input==GameInput{InputTypes::Keyboard, SDLK_SPACE}) return cabinetLocale::label(Ui::Space);
		if (input==GameInput{InputTypes::Keyboard, SDLK_UP}) return cabinetLocale::label(Ui::Up);
		if (input.Type==InputTypes::GameController && input.Value>=SDL_CONTROLLER_BUTTON_A && input.Value<=SDL_CONTROLLER_BUTTON_Y)
		{
			const char* names[]={cabinetLocale::label(Ui::PadCross),cabinetLocale::label(Ui::PadCircle),
				cabinetLocale::label(Ui::PadSquare),cabinetLocale::label(Ui::PadTriangle)};
			return names[input.Value];
		}
		return input.GetShortInputDescription();
	}
	std::string nudgeInputs(int device)
	{
		const auto& keys=options::Options.Key;
		if (device==2 &&
			keys[~GameBindings::LeftTableBump].Inputs[2]==GameInput{InputTypes::GameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT} &&
			keys[~GameBindings::RightTableBump].Inputs[2]==GameInput{InputTypes::GameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT} &&
			keys[~GameBindings::BottomTableBump].Inputs[2]==GameInput{InputTypes::GameController, SDL_CONTROLLER_BUTTON_DPAD_UP})
			return cabinetLocale::label(Ui::Dpad);
		std::string buttons;
		for(auto action : {GameBindings::LeftTableBump,GameBindings::RightTableBump,GameBindings::BottomTableBump})
		{
			if (keys[~action].Inputs[device].Type==InputTypes::None) continue;
			if (!buttons.empty()) buttons+=" / ";
			buttons+=binding(action,device);
		}
		return buttons.empty() ? "—" : buttons;
	}
	void quickControls()
	{
		ImGui::TextWrapped("%s",cabinetLocale::label(Ui::LaunchHelp));
		ImGui::Spacing();
		const auto label=cabinetLocale::label(Ui::Action);
		if (ImGui::BeginTable("##quick-reference",4,ImGuiTableFlags_RowBg|ImGuiTableFlags_PadOuterX|ImGuiTableFlags_SizingStretchProp))
		{
			ImGui::TableSetupColumn(label,ImGuiTableColumnFlags_WidthStretch,1.48f);
			ImGui::TableSetupColumn(cabinetLocale::label(Ui::Keyboard),ImGuiTableColumnFlags_WidthStretch,1.05f);
			ImGui::TableSetupColumn(cabinetLocale::label(Ui::Mouse),ImGuiTableColumnFlags_WidthStretch,.83f);
			ImGui::TableSetupColumn(cabinetLocale::label(Ui::Gamepad),ImGuiTableColumnFlags_WidthStretch,1.17f);
			ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
			for(int col=0;col<4;++col)
			{
				ImGui::TableSetColumnIndex(col);
				cabinetLocale::cellText(ImGui::TableGetColumnName(col),ImGui::GetColorU32(gold));
			}
			for(auto action : {GameBindings::LeftFlipper,GameBindings::RightFlipper,GameBindings::Plunger})
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::TextWrapped("%s",action==GameBindings::Plunger ? cabinetLocale::label(Ui::Launch) :
					action==GameBindings::LeftFlipper ? cabinetLocale::label(Ui::LeftFlipper) : cabinetLocale::label(Ui::RightFlipper));
				for(int device=0;device<3;++device)
				{
					ImGui::TableSetColumnIndex(device+1);
					ImGui::TextWrapped("%s",binding(action,device).c_str());
					if (device == 0)
						for (int slot = 3; slot < ControlOption::SlotCount; ++slot)
							if (options::Options.Key[~action].Inputs[slot].Type == InputTypes::Keyboard)
								ImGui::TextWrapped("%s", binding(action,slot).c_str());
				}
			}
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::TextWrapped("%s",cabinetLocale::label(Ui::Nudge));
			for(int device=0;device<3;++device)
			{
				ImGui::TableSetColumnIndex(device+1);
				ImGui::TextWrapped("%s",nudgeInputs(device).c_str());
			}
			ImGui::EndTable();
		}
		std::string sticks;
		if(options::Options.StickPlunger) sticks=cabinetLocale::label(Ui::LaunchStickHelp);
		if(options::Options.StickNudge)
		{
			if (!sticks.empty()) sticks+=" ";
			sticks+=cabinetLocale::label(Ui::NudgeStickHelp);
		}
		if (!sticks.empty()) hint(sticks.c_str());
		ImGui::Spacing();
		ImGui::TextColored(gold,"%s",cabinetLocale::label(Ui::Missions));
		ImGui::TextWrapped("%s",cabinetLocale::label(Ui::MissionHelp));
		ImGui::Spacing();
		const auto pause=binding(GameBindings::TogglePause,0), full=binding(GameBindings::ToggleFullScreen,0), cycle=binding(GameBindings::CycleWindowSize,0);
		ImGui::TextWrapped("%s", (pause+cabinetLocale::label(Ui::PauseHelp)+full+cabinetLocale::label(Ui::FullscreenHelp)+cycle+
			cabinetLocale::label(Ui::WindowHelp)).c_str());
	}
	// Keep the index and the text together so a click or one stick movement
	// selects a topic and its field markers without opening another window.
	int requestedCard=-1;
	std::string topicName(int index)
	{
		return helpTab==2?missionName(missionId(index)):std::string(guideText::title(index));
	}
	void reader(bool ft, bool enter)
	{
		const bool missions=helpTab==2;
		auto& index=missions?missionIndex:guideIndex;
		const int count=missions ? (rankFilter?4:IM_ARRAYSIZE(flightGuide::missions)) : IM_ARRAYSIZE(flightGuide::parts);
		const auto& style=ImGui::GetStyle();
		const float height=ImGui::GetFrameHeight()+2;
		const float pitch=height+style.ItemSpacing.y;
		const float room=std::max(2*pitch,ImGui::GetContentRegionAvail().y-keyHeight()-style.ItemSpacing.y);
		static float lastRoom=0;
		if(enter || room!=lastRoom) requestedCard=index;
		lastRoom=room;
		auto& context=*ImGui::GetCurrentContext();
		const auto panel=ImGui::GetCurrentWindow();
		const bool fromFooter=context.NavWindow==panel && context.NavMoveSubmitted &&
			context.NavMoveDir==ImGuiDir_Up && !(missions && missionId(index)==18) &&
			(context.NavId==panel->GetID(cabinetLocale::label(Ui::GuideNext)) ||
			 context.NavId==panel->GetID(cabinetLocale::label(Ui::GuideClose)) ||
			 context.NavId==panel->GetID(cabinetLocale::label(Ui::Back)));
		if(fromFooter) { ImGui::NavMoveRequestCancel(); requestedCard=index; }
		const bool seek=requestedCard>=0;
		const bool footer=enter || (seek && !fromFooter && context.NavWindow==ImGui::GetCurrentWindow());
		const bool back=footer && (requestedCard==count-1 || (!enter && requestedCard>0 &&
			context.NavId==ImGui::GetCurrentWindow()->GetID(cabinetLocale::label(Ui::Back))));
		if(seek)
		{
			index=Clamp(requestedCard,0,count-1);
			requestedCard=-1;
			ImGui::SetNextWindowScroll({0,index*pitch});
		}
		ImGui::BeginChild(missions?"##missions":"##guide",{0,room},false,
			ImGuiWindowFlags_NavFlattened|ImGuiWindowFlags_AlwaysVerticalScrollbar);
		auto w=ImGui::GetCurrentWindow();
		auto& nav=*ImGui::GetCurrentContext();
		const bool inList=nav.NavWindow==w && nav.NavId==w->GetID(topicName(index).c_str());
		if(!seek && inList && nav.NavMoveSubmitted)
		{
			const int delta=nav.NavMoveDir==ImGuiDir_Down || nav.NavMoveDir==ImGuiDir_Right ? 1 :
				nav.NavMoveDir==ImGuiDir_Up || nav.NavMoveDir==ImGuiDir_Left ? -1 : 0;
			const bool vertical=nav.NavMoveDir==ImGuiDir_Up || nav.NavMoveDir==ImGuiDir_Down;
			const float y=ImGui::GetScrollY(), start=index*pitch;
			// A tall article must remain readable using only the D-pad.
			const float end=w->ContentSize.y-(count-index-1)*pitch-room;
			const bool stages=missions && missionId(index)==18;
			if(vertical && ((delta>0 && y+2<end) || (delta<0 && y>start+2)))
			{
				ImGui::NavMoveRequestCancel();
				ImGui::SetScrollY(delta>0 ? std::min(end,y+room*.76f) : std::max(start,y-room*.76f));
			}
			else if(delta && index+delta>=0 && index+delta<count && !(stages && vertical && delta>0))
			{
				ImGui::NavMoveRequestCancel();
				requestedCard=index+delta;
			}
		}
		for(int i=0;i<count;++i)
		{
			const auto item=topicName(i);
			const auto name=item.c_str();
			const bool active=index==i;
			const auto p=ImGui::GetCursorScreenPos();
			const float width=ImGui::GetContentRegionAvail().x-4;
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.f);
			const bool click=ImGui::Button(name,{width,height});
			ImGui::PopStyleVar();
			if(active && seek && !footer)
			{
				ImGui::SetFocusID(w->GetID(name),w);
				nav.NavDisableHighlight=false;
			}
			if(!active && (click || (ImGui::IsItemFocused() && nav.NavJustMovedToId==w->GetID(name))))
				requestedCard=i;
			if(ImGui::IsItemVisible())
			{
				auto dl=ImGui::GetWindowDrawList();
				const auto q=ImGui::GetItemRectMax();
				const bool hot=ImGui::IsItemHovered();
				dl->AddRectFilled(p,q,active ? IM_COL32(69,55,43,245) : hot ? IM_COL32(46,66,84,255) : IM_COL32(29,40,56,235),3);
				if(active) dl->AddRectFilled(p,{p.x+3,q.y},cabinetMenuArt::amber);
				char number[6]; SDL_snprintf(number,sizeof number,"%02d",i+1);
				const float cy=p.y+height*.5f;
				dl->AddText({p.x+10,cy-ImGui::GetFontSize()*.5f},active?cabinetMenuArt::amber:IM_COL32(145,162,183,255),number);
				const float fs=std::min(ImGui::GetFontSize(),(width-54)/ImGui::GetFont()->CalcTextSizeA(1,FLT_MAX,0,name).x);
				dl->AddText(ImGui::GetFont(),fs,{p.x+42,cy-fs*.5f},active?cabinetMenuArt::amber:IM_COL32(232,237,245,255),name);
			}
			if(active)
			{
				ImGui::Indent(10);
				ImGui::PushTextWrapPos(ImGui::GetWindowContentRegionMax().x-9);
				if(missions) missionManual(ft);
				else tableManual(ft);
				ImGui::PopTextWrapPos();
				ImGui::Unindent(10);
				ImGui::Spacing();
			}
		}
		if(seek) ImGui::SetScrollY(index*pitch);
		ImGui::EndChild();
		const float width=(ImGui::GetContentRegionAvail().x-2*style.ItemSpacing.x)/3;
		if(back) ImGui::SetKeyboardFocusHere();
		ImGui::BeginDisabled(index==0);
		if(button(cabinetLocale::label(Ui::Back),false,width)) requestedCard=index-1;
		ImGui::EndDisabled();
		ImGui::SameLine();
		if(footer && !back) ImGui::SetKeyboardFocusHere();
		ImGui::BeginDisabled(index+1==count);
		if(button(cabinetLocale::label(Ui::GuideNext),false,width)) requestedCard=index+1;
		ImGui::EndDisabled();
		ImGui::SameLine();
		if(button(cabinetLocale::label(Ui::GuideClose),false,width)) GameMenu::Help();
	}

	void helpSheet()
	{
		const Ui sections[]={Ui::Controls,Ui::GuideTab,Ui::FlightTab};
		const float width=(ImGui::GetContentRegionAvail().x-2*ImGui::GetStyle().ItemSpacing.x)/3;
		bool enter=focusNext;
		focusNext=false;
		for(int i=0;i<3;++i)
		{
			if(i) ImGui::SameLine();
			if(button(cabinetLocale::label(sections[i]),helpTab==i,width))
			{
				helpTab=i;
				resetScroll=enter=true;
			}
		}
		if(!helpTab)
		{
			ImGui::BeginChild("##bindings",{0,-keyHeight()-ImGui::GetStyle().ItemSpacing.y},false,ImGuiWindowFlags_NavFlattened);
			quickControls();
			ImGui::EndChild();
			if(enter) ImGui::SetKeyboardFocusHere();
			if(button(cabinetLocale::label(Ui::GuideClose))) GameMenu::Help();
			return;
		}
		// Changing a tab only changes the reference sheet. The manual
		// variant is displayed here only when selected in settings.
		const int tabs=pb::ManualRules?3:2;
		const float tabWidth=(ImGui::GetContentRegionAvail().x-(tabs-1)*ImGui::GetStyle().ItemSpacing.x)/tabs;
		for(int mode=0;mode<tabs;++mode)
		{
			if(mode) ImGui::SameLine();
			if(button(rulesName(mode),readingRules==mode,tabWidth))
			{
				readingRules=mode;
				enter=true;
			}
		}
		if(helpTab==2)
		{
			const int target=pb::ManualRules ? (readingRules==0?0:1) : !pb::MaxisRules;
			if(!pb::FullTiltMode && !high_score::pending() &&
				button(cabinetLocale::rulesText(Ui::TryRules,target==1).c_str(),false,-1,Icon::Play))
			{
				trialRules=target;
				if(pb::game_mode==GameModes::GameOver) startOtherRules();
				else go(Page::TryRules);
				return;
			}
			const int previous=rankFilter;
			guidePicker("##rank",rankFilter,6,rankGroup);
			if(rankFilter!=previous) { missionIndex=0; enter=true; }
		}
		reader(readingRules!=0,enter);
	}
	void record()
	{
		auto entry = high_score::pending();
		if (!entry) { GameMenu::Scores(); return; }
		ImGui::TextColored(gold, "%s   ·   %s %d",
			pb::FairMode ? cabinetLocale::label(Ui::Meditative) : cabinetLocale::label(Ui::Classic),
			cabinetLocale::label(Ui::Rank), entry->Position+1);
		auto p = ImGui::GetCursorScreenPos();
		auto w = ImGui::GetContentRegionAvail().x;
		ImGui::GetWindowDrawList()->AddRectFilled(p,{p.x+w,p.y+52},IM_COL32(19,25,36,255),4.f);
		CabinetDisplay::DrawNumber(std::to_string(entry->Entry.Score),p.x+w-14,p.y+26,3.7f,IM_COL32(255,203,118,255));
		ImGui::Dummy({w,52});
		ImGui::Spacing();
		ImGui::TextUnformatted(cabinetLocale::label(Ui::Pilot));
		primaryFocus();
		ImGui::SetNextItemWidth(-1);
		const bool submitted = ImGui::InputText("##pilot",entry->Entry.Name,sizeof(entry->Entry.Name),
			ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		const bool padSubmit = (ImGui::IsItemFocused() || ImGui::IsItemActive()) &&
		                       ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false);
		if (button(cabinetLocale::label(Ui::SaveName),true) || submitted || padSubmit) endRecord(true);
	}
}
void GameMenu::SelectCabinetPaint(int preset)
{
	// Older study profiles store the release plate as 0 and muted as 2.
	options::Options.CabinetPaint = 2-preset;
	paintNoticeUntil = SDL_GetTicks64()+1100;
}

void GameMenu::SetLanguage(const char* code)
{
	if (!cabinetLocale::find(code)) return;
	translations::SetCurrentLanguage(code);
	options::Options.Language.V=code;
	options::Options.Language.Save();
	if (ImGui::GetIO().IniFilename) ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
	for (auto box : {pb::InfoTextBox,pb::MissTextBox})
		if (box)
			for (auto message=box->CurrentMessage;message;message=message->NextMessage) message->Translate();
	winmain::UpdateWindowTitle();
}
void GameMenu::Style()
{
	auto& s=ImGui::GetStyle();
	s.WindowRounding=0; s.ChildRounding=0; s.FrameRounding=2; s.PopupRounding=3;
	s.WindowBorderSize=0; s.PopupBorderSize=1; s.FrameBorderSize=1; s.FramePadding=ImVec2(9,4);
	s.ItemSpacing=ImVec2(8,6); s.CellPadding=ImVec2(4,3); s.ButtonTextAlign=ImVec2(.07f,.5f);
	s.ScrollbarSize=8; s.GrabRounding=1;
	auto* c=s.Colors;
	c[ImGuiCol_Text]=ImVec4(.94f,.95f,.97f,1);
	c[ImGuiCol_WindowBg]=ImVec4(.055f,.068f,.10f,.99f);
	c[ImGuiCol_PopupBg]=ImVec4(.08f,.10f,.14f,1);
	c[ImGuiCol_Button]=ImVec4(.13f,.16f,.22f,1);
	c[ImGuiCol_ButtonHovered]=c[ImGuiCol_HeaderHovered]=ImVec4(.20f,.25f,.33f,1);
	c[ImGuiCol_ButtonActive]=c[ImGuiCol_HeaderActive]=ImVec4(.25f,.30f,.39f,1);
	c[ImGuiCol_FrameBg]=ImVec4(.073f,.106f,.143f,1); c[ImGuiCol_FrameBgHovered]=c[ImGuiCol_ButtonHovered];
	c[ImGuiCol_Header]=ImVec4(.18f,.28f,.35f,1);
	c[ImGuiCol_Border]=ImVec4(.34f,.39f,.44f,.8f);
	c[ImGuiCol_TableHeaderBg]=ImVec4(.12f,.17f,.22f,1);
	c[ImGuiCol_TableRowBg]=ImVec4(.043f,.071f,.106f,.92f);
	c[ImGuiCol_TableRowBgAlt]=ImVec4(.10f,.14f,.19f,.92f);
	c[ImGuiCol_Separator]=ImVec4(.39f,.48f,.54f,.65f);
	c[ImGuiCol_TextDisabled]=ImVec4(.67f,.75f,.81f,1);
	c[ImGuiCol_CheckMark]=c[ImGuiCol_SliderGrab]=c[ImGuiCol_NavHighlight]=gold;
	c[ImGuiCol_SliderGrabActive]=ImVec4(1,.86f,.55f,1);
}
void GameMenu::Scores() { if (!open) openHome(); selectScores(pb::FairMode); go(Page::Scores); }
bool GameMenu::ScoreShoulder(Uint8 button, bool pressed)
{
	if (!open || page != Page::Scores ||
		(button != SDL_CONTROLLER_BUTTON_LEFTSHOULDER && button != SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) return false;
	if (pressed) { selectScores(!scoreMode); focusScoreTab=true; }
	return true;
}
bool GameMenu::ViewingMeditativeScores() { return open && page==Page::Scores && scoreMode; }
void GameMenu::SetTitleFont(ImFont* font) { titleFont=font; }
void GameMenu::SetBodyFont(ImFont* font) { bodyFont=font; }
void GameMenu::ReleaseArt() { cabinetMenuArt::release(); }
void GameMenu::Help(int tab,int index,int stage)
{
	if (open && page==Page::TryRules) { go(Page::Help); return; }
	if (open && page==Page::Help)
	{
		if (helpFromGame) resume(true);
		else go(beforeHelp);
		return;
	}
	helpFromGame=!open;
	if (!open) openHome();
	helpTab=tab;
	if(index>=0)
	{
		if(tab==1) guideIndex=Clamp(index,0,30);
		if(tab==2) { rankFilter=0; missionIndex=Clamp(index,0,16); stormStep=Clamp(stage,0,7); }
	}
	readingRules=activeRules();
	beforeHelp=page;
	go(Page::Help);
}
int GameMenu::GuideTopic() { return helpTab==2 ? missionId(missionIndex) : guideIndex; }
bool GameMenu::IsHelpOpen() { return open && page==Page::Help; }
void GameMenu::ConfirmClearScores() { go(Page::ClearScores); }
void GameMenu::QuitConfirmation() { if (!open) openHome(); go(Page::Quit); }
void GameMenu::Toggle()
{
	if (!open) openHome();
	else if (page==Page::TryRules) go(Page::Help);
	else if (page==Page::Help) Help();
	else if (page==Page::Record) endRecord(false);
	else if (page==Page::ClearScores) go(Page::Scores);
	else if (page!=Page::Home) go(Page::Home);
	else resume(true);
}
void GameMenu::Controls() { if (!open) openHome(); go(Page::Controls); }
void GameMenu::Settings() { if (!open) openHome(); go(Page::Settings); }
bool GameMenu::IsOpen() { return open; }

void GameMenu::Draw()
{
	render::GuideRect={};
	if (!open && SDL_GetTicks64()<paintNoticeUntil) {
		const char* text=paintName(2-options::Options.CabinetPaint.V);
		const auto size=ImGui::CalcTextSize(text);
		const ImVec2 pos{ImGui::GetIO().DisplaySize.x-size.x-20,12};
		auto draw=ImGui::GetForegroundDrawList();
		draw->AddRectFilled({pos.x-6,pos.y-3},{pos.x+size.x+6,pos.y+size.y+3},IM_COL32(10,14,23,232),3);
		draw->AddText(pos,IM_COL32(220,224,237,255),text);
	}
	if (high_score::pending() && (!open || (page!=Page::Record && !(page==Page::Help && beforeHelp==Page::Record))))
	{
		if (!open) openHome();
		go(Page::Record);
	}
	if (!open) return;
	// ImGui 1.89 sends Enter to editors and Space to buttons. Also activate
	// the highlighted menu item on either Enter, once per physical press.
	auto& nav=*ImGui::GetCurrentContext();
	if (nav.NavId && !nav.ActiveId && !nav.NavDisableHighlight && !options::WaitingForInput() &&
	    (ImGui::IsKeyPressed(ImGuiKey_Enter,false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter,false)))
	{
		nav.NavInputSource=ImGuiInputSource_Keyboard;
		nav.NavActivateId=nav.NavActivateDownId=nav.NavActivatePressedId=nav.NavId;
		nav.NavActivateInputId=nav.NavId;
	}
	const ImVec2 size=ImGui::GetIO().DisplaySize;
	if (size.x<=0 || size.y<=0) return;
	const bool controls=page==Page::Controls, help=page==Page::Help;
	const float minWidth=controls ? 580.f : help ? (helpTab?340.f:446.f) : 330.f;
	const float panelWidth=std::min(size.x,Clamp(size.x*(controls?.64f:help?(helpTab?.39f:.50f):.405f),
		minWidth,controls?830.f:help?650.f:565.f));
	float edge=size.x-panelWidth;
	if(page==Page::Home || (help && helpTab))
	{
		// Freeze nudges and keep the whole board beside the open reference panel.
		auto& r=render::GuideRect=render::DestinationRect;
		const int edgePx=int(edge*ImGui::GetIO().DisplayFramebufferScale.x);
		if(r.x+r.w*1095.f/1800.f>edgePx)
		{
			const int width=std::min(r.w,edgePx*1800/1095);
			const int height=width*r.h/std::max(r.w,1);
			r={std::max(0,edgePx-width*1095/1800),r.y+(r.h-height)/2,width,height};
		}
	}
	cabinetMenuArt::bezel(edge,panelWidth,size.y);
	ImGui::SetNextWindowBgAlpha(0.f);
	ImGui::SetNextWindowPos(ImVec2(edge,0)); ImGui::SetNextWindowSize(ImVec2(panelWidth,size.y));
	const float padding=Clamp(panelWidth*.054f,23.f,34.f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(padding, Clamp(size.y*.042f,16.f,52.f)));
	ImGui::Begin("##FlightMenu",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoMove|
		ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoCollapse);
	ImGui::PopStyleVar(); // Begin has captured the bezel padding. Popups use their own margins.
	if (resetScroll) { ImGui::SetScrollY(0); resetScroll=false; }
	if(bodyFont) ImGui::PushFont(bodyFont);
	ImGui::SetWindowFontScale(Clamp(size.y/640.f,.90f,1.20f));
	if (page==Page::Home)
	{
		const bool compact=size.y<490.f;
		if(compact) ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(8,3));
		cabinetMenuArt::masthead("SPACE CADET",titleFont,true);
		const bool change=pb::RulesChanged();
		if(!compact) ImGui::Dummy(ImVec2(0,Clamp(size.y*.015f,4.f,18.f)));
		primaryFocus();
		const char* mode=cabinetLocale::label(Ui::Meditative);
		float modeWidth=ImGui::CalcTextSize(mode).x+ImGui::GetFrameHeight()+ImGui::GetStyle().ItemInnerSpacing.x;
		float buttonWidth=std::max(76.f,ImGui::GetContentRegionAvail().x-modeWidth-ImGui::GetStyle().ItemSpacing.x-2);
		const bool newGame=change || pb::game_mode==GameModes::GameOver;
		if (button(newGame ? cabinetLocale::label(Ui::Play) : cabinetLocale::label(Ui::Resume),true,buttonWidth,Icon::Play)) play();
		ImGui::SameLine();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY()+std::max(0.f,(keyHeight()-ImGui::GetFrameHeight())*.5f));
		if (ImGui::Checkbox(mode,&options::Options.FairRules.V))
		{
			options::Options.FairRules.Save();
			if (ImGui::GetIO().IniFilename) ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
		}
		if (ImGui::IsItemHovered())
			cabinetLocale::tooltip(Ui::FairHelp);
		if (!pb::FullTiltMode) ruleSelector();
		if (button(cabinetLocale::label(Ui::Settings),false,-1,Icon::Settings)) Settings();
		if (button(cabinetLocale::label(Ui::Controls),false,-1,Icon::Controls)) go(Page::Controls);
		if (button(cabinetLocale::label(Ui::Scores),false,-1,Icon::Scores)) Scores();
		if (button(cabinetLocale::label(Ui::GuideTab),false,-1,Icon::Help)) Help(1);
		if (button(cabinetLocale::label(Ui::FlightTab),false,-1,Icon::Missions)) Help(2);
		ImGui::Spacing();
		if (button(cabinetLocale::label(Ui::QuitGame),false,-1,Icon::Power)) go(Page::Quit);
		if (change) hint(cabinetLocale::label(Ui::ModeChange));
		if (pb::game_mode!=GameModes::GameOver)
			ImGui::TextColored(gold,"%s",rulesName(activeRules()));
		currentMission();
		if (!change && pb::game_mode==GameModes::GameOver) hint(options::NewGamePrompt(cabinetLocale::label(Ui::NewGame)).c_str());
		cabinetMenuArt::starChart();
		if(compact) ImGui::PopStyleVar();
	}
	else
	{
		const char* header = page==Page::Settings ? cabinetLocale::label(Ui::Settings) : page==Page::Controls ? cabinetLocale::label(Ui::Controls) :
			page==Page::Scores ? cabinetLocale::label(Ui::Scores) : page==Page::Record ? cabinetLocale::label(Ui::NewScore) :
			page==Page::ClearScores ? cabinetLocale::label(Ui::ClearQuestion) :
			page==Page::TryRules ? cabinetLocale::label(Ui::TableRules) :
			page==Page::Help ? cabinetLocale::label(Ui::HowToPlay) : cabinetLocale::label(Ui::Quit);
		cabinetMenuArt::masthead(header,titleFont,false);
		const bool tryRules=page==Page::TryRules;
		if (page!=Page::Record && page!=Page::Scores && page!=Page::Help) primaryFocus();
		if (page==Page::Settings) displayAndSound();
		else if (page==Page::Controls) options::DrawControlBindings();
		else if (page==Page::Help) helpSheet();
		else if (page==Page::TryRules)
		{
			subhead(cabinetLocale::rulesText(Ui::RulesLabel,trialRules==1).c_str());
			ImGui::TextWrapped("%s",cabinetLocale::label(Ui::ModeChange));
			ImGui::Spacing();
			if(button(cabinetLocale::label(Ui::Back))) go(Page::Help);
			if(button(cabinetLocale::label(Ui::Play),true,-1,Icon::Play)) startOtherRules();
		}
		else if (page==Page::Scores) scores();
		else if (page==Page::Record) record();
		else if (page==Page::ClearScores)
		{
			hint(scoreMode ? cabinetLocale::label(Ui::ClearMeditative) :
				cabinetLocale::label(Ui::ClearClassic));
			if (button(cabinetLocale::label(Ui::EraseScores)))
			{
				high_score::erase_records(scoreMode);
				selectScores(scoreMode);
				go(Page::Scores);
			}
		}
		else
		{
			hint(cabinetLocale::label(Ui::QuitQuestion));
			if (button(cabinetLocale::label(Ui::ConfirmQuit))) { SDL_Event quit{SDL_QUIT}; SDL_PushEvent(&quit); }
		}
		if (!help && page!=Page::Record && !tryRules)
		{
			ImGui::Spacing();
			if(button(cabinetLocale::label(Ui::Back),false,-1,Icon::Back)) Toggle();
		}
	}
	if(bodyFont) ImGui::PopFont();
	ImGui::End();
}
