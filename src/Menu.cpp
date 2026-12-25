#include "Menu.h"

#include "Events.h"
#include "ExternalBars.h"
#include "HUDElements.h"
#include "HUDManager.h"
#include "Settings.h"
#include "Utils.h"

#pragma warning(push)
#pragma warning(disable: 4099 5054)
#include "SKSEMenuFramework.h"
#pragma warning(pop)

namespace Menu
{
	namespace
	{
		constexpr auto kDefaultPath = "Data/MCM/Config/ImmersiveHUD/settings.ini";
		constexpr auto kUserPath = "Data/MCM/Settings/ImmersiveHUD.ini";
		constexpr auto kCachePath = "Data/SKSE/Plugins/ImmersiveHUD_Cache.ini";

		constexpr const char* kModes[] = { "Visible", "Immersive", "Hidden", "Ignored", "Interior", "Exterior", "In combat", "Not in combat",
			"Weapon drawn", "Locked on (TDM)" };

		struct Widget
		{
			std::string              name;
			std::vector<std::string> paths;  // Flash paths in the HUD movie, or the names of separate menus
		};

		// The pages keep their own copy of the INI (render thread); the running settings are reloaded on the game thread after a change.
		struct Model
		{
			CSimpleIniA                                   ini;
			std::map<std::string, Widget>                 widgets;  // by INI key
			int                                           lastFrame = -100;
			bool                                          dirty = false;
		};

		Model             model;
		std::atomic<bool> capturing{ false };
		std::atomic<int>  captured{ 0 };

		// The box around the element being pointed at. The menu (render thread) says what; the game thread measures it.
		struct Box
		{
			float x0, y0, x1, y1;  // 0..1 of the screen
		};

		std::mutex       boxLock;
		std::vector<Box> boxes;
		std::string      boxesFor;
		std::string      wanted;       // label of the pointed-at row this frame
		int              wantedFrame = -100;
		int              measuredFrame = -100;

		void Measure(const std::string& a_label, const std::vector<std::string>& a_paths)  // game thread
		{
			std::vector<Box> found;
			const auto       ui = RE::UI::GetSingleton();
			for (const auto& path : a_paths) {
				const bool inHud = path.starts_with("_root");
				const auto menu = ui ? ui->GetMenu(inHud ? std::string_view(RE::HUDMenu::MENU_NAME) : std::string_view(path)) : nullptr;
				const auto movie = menu ? menu->uiMovie : nullptr;
				RE::GFxValue root;
				RE::GFxValue element;
				RE::GFxValue bounds;
				if (!movie || !movie->GetVariable(&root, "_root") || !movie->GetVariable(&element, inHud ? path.c_str() : "_root") ||
					!element.IsDisplayObject() || !element.Invoke("getBounds", &bounds, &root, 1) || !bounds.IsObject()) {
					continue;
				}
				double       v[4]{};
				const char*  names[4] = { "xMin", "yMin", "xMax", "yMax" };
				bool         valid = true;
				for (int i = 0; i < 4; ++i) {
					RE::GFxValue member;
					valid = valid && bounds.GetMember(names[i], &member) && member.IsNumber();
					if (valid) {
						v[i] = member.GetNumber();
						valid = std::abs(v[i]) < 100000.0;  // an empty clip reports huge sentinel values
					}
				}
				if (!valid || v[2] <= v[0] || v[3] <= v[1]) {
					continue;
				}
				auto        stage = movie->GetVisibleFrameRect();
				const float unit = (stage.right - stage.left) > 5000.0f ? 20.0f : 1.0f;  // twips or pixels
				const float left = stage.left / unit;
				const float top = stage.top / unit;
				const float width = (stage.right - stage.left) / unit;
				const float height = (stage.bottom - stage.top) / unit;
				if (width <= 0.0f || height <= 0.0f) {
					continue;
				}
				const Box box{ (static_cast<float>(v[0]) - left) / width, (static_cast<float>(v[1]) - top) / height,
					(static_cast<float>(v[2]) - left) / width, (static_cast<float>(v[3]) - top) / height };
				if ((box.x1 - box.x0) * (box.y1 - box.y0) < 0.8f) {  // a box around the whole screen says nothing
					found.push_back(box);
				}
			}
			const std::scoped_lock lock(boxLock);
			boxes = std::move(found);
			boxesFor = a_label;
		}

		// Call while the row is pointed at or its list is open.
		void Outline(const std::string& a_label, const std::vector<std::string>& a_paths)
		{
			const int frame = ImGuiMCP::GetFrameCount();
			if (wanted != a_label || frame - measuredFrame > 15) {
				measuredFrame = frame;
				SKSE::GetTaskInterface()->AddUITask([a_label, a_paths]() { Measure(a_label, a_paths); });
			}
			wanted = a_label;
			wantedFrame = frame;
		}

		void DrawOutline()
		{
			using namespace ImGuiMCP;
			if (GetFrameCount() - wantedFrame > 1) {
				return;
			}
			const std::scoped_lock lock(boxLock);
			if (boxesFor != wanted) {
				return;
			}
			const ImVec2 screen = GetIO()->DisplaySize;
			auto*        list = GetForegroundDrawList();
			for (const auto& box : boxes) {
				const ImVec2 a{ box.x0 * screen.x - 4.0f, box.y0 * screen.y - 4.0f };
				const ImVec2 b{ box.x1 * screen.x + 4.0f, box.y1 * screen.y + 4.0f };
				ImDrawListManager::AddRect(list, a, b, IM_COL32(255, 220, 60, 255), 3.0f, 0, 3.0f);
				const ImVec2 text{ std::clamp(a.x, 0.0f, screen.x - 200.0f), a.y > 24.0f ? a.y - 20.0f : b.y + 4.0f };
				ImDrawListManager::AddText(list, ImVec2{ text.x + 1.0f, text.y + 1.0f }, IM_COL32(0, 0, 0, 255), wanted.c_str());
				ImDrawListManager::AddText(list, text, IM_COL32(255, 220, 60, 255), wanted.c_str());
			}
		}

		void LoadModel()
		{
			model.ini.Reset();
			model.ini.SetUnicode();
			std::error_code ec;
			if (fs::exists(kDefaultPath, ec)) {
				model.ini.LoadFile(kDefaultPath);
			}
			if (fs::exists(kUserPath, ec)) {
				model.ini.LoadFile(kUserPath);
			}

			model.widgets.clear();
			CSimpleIniA cache;
			cache.SetUnicode();
			if (!fs::exists(kCachePath, ec) || cache.LoadFile(kCachePath) < 0) {
				return;
			}
			std::set<std::string> vanilla;
			for (const auto& def : HUDElements::Get()) {
				vanilla.insert(def.paths.begin(), def.paths.end());
			}
			CSimpleIniA::TNamesDepend keys;
			cache.GetAllKeys("PathCache", keys);
			for (const auto& key : keys) {
				if (vanilla.contains(key.pItem)) {
					continue;
				}
				const auto name = Utils::GetWidgetDisplayName(cache.GetValue("PathCache", key.pItem, ""));
				auto& widget = model.widgets["iMode_" + Utils::SanitizeName(name)];
				widget.name = name;
				widget.paths.emplace_back(key.pItem);
			}
		}

		// Writes one value into the user's INI only, so shipped defaults are never copied into it.
		void Write(const char* a_section, const char* a_key, const std::string& a_value)
		{
			model.ini.SetValue(a_section, a_key, a_value.c_str());

			CSimpleIniA user;
			user.SetUnicode();
			std::error_code ec;
			if (fs::exists(kUserPath, ec)) {
				user.LoadFile(kUserPath);
			}
			fs::create_directories(fs::path(kUserPath).parent_path(), ec);
			user.SetValue(a_section, a_key, a_value.c_str());
			if (user.SaveFile(kUserPath) < 0) {
				logger::error("Menu: could not write {}", kUserPath);
			}
			model.dirty = true;
		}

		void Apply()
		{
			if (model.dirty && !ImGuiMCP::IsMouseDown(0)) {  // a slider being dragged is applied when it is let go
				model.dirty = false;
				SKSE::GetTaskInterface()->AddUITask([]() { HUDManager::GetSingleton()->Reset(false); });
			}
		}

		void BeginPage()
		{
			const int frame = ImGuiMCP::GetFrameCount();
			if (frame - model.lastFrame > 1) {
				LoadModel();
			}
			model.lastFrame = frame;
		}

		void Help(const char* a_text)
		{
			if (a_text && ImGuiMCP::IsItemHovered()) {
				ImGuiMCP::SetTooltip("%s", a_text);
			}
		}

		void Toggle(const char* a_label, const char* a_section, const char* a_key, bool a_default, const char* a_help = nullptr)
		{
			bool value = model.ini.GetBoolValue(a_section, a_key, a_default);
			if (ImGuiMCP::Checkbox(a_label, &value)) {
				Write(a_section, a_key, value ? "1" : "0");
			}
			Help(a_help);
		}

		void IntSlider(const char* a_label, const char* a_section, const char* a_key, int a_default, int a_min, int a_max, const char* a_help = nullptr)
		{
			int value = static_cast<int>(model.ini.GetLongValue(a_section, a_key, a_default));
			if (ImGuiMCP::SliderInt(a_label, &value, a_min, a_max)) {
				Write(a_section, a_key, std::to_string(value));
			}
			Help(a_help);
		}

		void FloatSlider(const char* a_label, const char* a_section, const char* a_key, float a_default, float a_min, float a_max, const char* a_format,
			const char* a_help = nullptr)
		{
			float value = static_cast<float>(model.ini.GetDoubleValue(a_section, a_key, a_default));
			if (ImGuiMCP::SliderFloat(a_label, &value, a_min, a_max, a_format)) {
				Write(a_section, a_key, fmt::format("{:.1f}", value));
			}
			Help(a_help);
		}

		void ModeCombo(const char* a_label, const char* a_section, const std::string& a_key, int a_default, const std::vector<std::string>& a_paths = {})
		{
			int value = std::clamp(static_cast<int>(model.ini.GetLongValue(a_section, a_key.c_str(), a_default)), 0, 9);
			const auto id = fmt::format("{}##{}", a_label, a_key);
			bool pointed = false;
			if (ImGuiMCP::BeginCombo(id.c_str(), kModes[value])) {
				pointed = true;
				for (int i = 0; i < static_cast<int>(std::size(kModes)); ++i) {
					if (ImGuiMCP::Selectable(kModes[i], i == value)) {
						Write(a_section, a_key.c_str(), std::to_string(i));
					}
				}
				ImGuiMCP::EndCombo();
			} else {
				pointed = ImGuiMCP::IsItemHovered();
			}
			if (pointed && !a_paths.empty()) {
				Outline(a_label, a_paths);
			}
		}

		bool __stdcall OnInput(RE::InputEvent* a_event)
		{
			if (!capturing.load() || !a_event) {
				return false;
			}
			const auto* button = a_event->AsButtonEvent();
			if (!button || !button->IsDown()) {
				return false;
			}
			auto code = button->GetIDCode();
			if (button->GetDevice() == RE::INPUT_DEVICE::kGamepad) {
				code = Events::InputEventSink::GetSingleton()->RemapGamepadCode(code);
			} else if (button->GetDevice() != RE::INPUT_DEVICE::kKeyboard) {
				return false;  // the click that started the capture is not a key
			}
			capturing.store(false);
			if (code != 1) {  // Escape cancels
				captured.store(static_cast<int>(code));
			}
			return true;
		}

		void __stdcall RenderGeneral()
		{
			using namespace ImGuiMCP;
			BeginPage();

			if (const int key = captured.exchange(0)) {
				Write("HUD", "iToggleKey", std::to_string(key));
			}
			const auto key = model.ini.GetLongValue("HUD", "iToggleKey", 45);
			Text("Toggle key: scan code %ld (45 = X)", key);
			SameLine();
			if (Button(capturing.load() ? "Press a key (Esc cancels)##key" : "Change##key")) {
				capturing.store(!capturing.load());
			}

			Toggle("Hold mode (visible only while the key is held)", "HUD", "bHoldMode", false);
			Toggle("Start visible after loading a save", "HUD", "bStartVisible", false);
			Toggle("Always show in combat", "HUD", "bShowInCombat", false);
			Toggle("Always show with a weapon drawn", "HUD", "bShowWeaponDrawn", false);
			FloatSlider("Display duration (seconds, 0 = until toggled)", "HUD", "fDisplayDuration", 0.0f, 0.0f, 10.0f, "%.1f");
			IntSlider("Fade-in speed", "HUD", "iFadeInSpeed", 10, 1, 20);
			IntSlider("Fade-out speed", "HUD", "iFadeOutSpeed", 5, 1, 20);
			FloatSlider("HUD opacity when hidden (%)", "HUD", "fHUDOpacityMin", 0.0f, 0.0f, 100.0f, "%.0f");
			FloatSlider("HUD opacity when shown (%)", "HUD", "fHUDOpacityMax", 100.0f, 0.0f, 100.0f, "%.0f");

			SeparatorText("Crosshair and sneak meter");
			Toggle("Contextual crosshair", "Crosshair", "bEnabled", true);
			Toggle("Hide the crosshair while aiming", "Crosshair", "bHideWhileAiming", false);
			Toggle("Hide the crosshair while sneaking", "Crosshair", "bHideWhileSneaking", false);
			Toggle("Contextual sneak meter", "SneakMeter", "bEnabled", true);
			FloatSlider("Crosshair / sneak opacity, idle (%)", "HUD", "fContextOpacityMin", 0.0f, 0.0f, 100.0f, "%.0f");
			FloatSlider("Crosshair / sneak opacity, active (%)", "HUD", "fContextOpacityMax", 100.0f, 0.0f, 100.0f, "%.0f");

			SeparatorText("Debug");
			Toggle("Dump the HUD structure to the log on the next toggle", "HUD", "bDumpHUD", false);
			Toggle("Log menu flags", "HUD", "bLogMenuFlags", false);
			Apply();
		}

		void __stdcall RenderElements()
		{
			using namespace ImGuiMCP;
			BeginPage();

			constexpr const char* kBars[] = { "iMode_Health", "iMode_Magicka", "iMode_Stamina" };
			bool                  hidden = true;
			for (const auto* bar : kBars) {
				hidden = hidden && model.ini.GetLongValue("HUDElements", bar, 1) == Settings::kHidden;
			}
			if (Checkbox("Keep the game's health, magicka and stamina bars hidden (another HUD shows them)", &hidden)) {
				for (const auto* bar : kBars) {
					Write("HUDElements", bar, std::to_string(hidden ? Settings::kHidden : Settings::kImmersive));
				}
			}
			Help("For TrueHUD-based HUDs: the three bars at the bottom never appear. The other HUD is a widget and still follows the toggle key.");
			if (IsItemHovered()) {
				std::vector<std::string> paths;
				for (const auto& def : HUDElements::Get()) {
					for (const auto* bar : kBars) {
						if (std::strcmp(def.id, bar) == 0) {
							paths.insert(paths.end(), def.paths.begin(), def.paths.end());
						}
					}
				}
				Outline("Health, magicka, stamina", paths);
			}
			Separator();

			struct Row
			{
				const char* key;
				const char* label;
			};
			constexpr Row kRows[] = { { "iMode_Health", "Health" }, { "iMode_Magicka", "Magicka" }, { "iMode_Stamina", "Stamina" },
				{ "iMode_Compass", "Compass" }, { "iMode_Crosshair", "Crosshair" }, { "iMode_StealthMeter", "Stealth meter" },
				{ "iMode_EnemyHealth", "Enemy health" }, { "iMode_ShoutMeter", "Shout meter" }, { "iMode_Ammo", "Arrow count" },
				{ "iMode_EnchantLeft", "Enchantment charge (left)" }, { "iMode_EnchantRight", "Enchantment charge (right)" },
				{ "iMode_EnchantCombined", "Combined charge (SkyHUD)" }, { "iMode_FloatingQuestMarker", "Floating quest markers" },
				{ "iMode_Temperature", "Temperature (Survival)" }, { "iMode_TimeDisplay", "Time display" } };
			for (const auto& row : kRows) {
				const int fallback = std::strcmp(row.key, "iMode_StealthMeter") == 0 ? 3 : (std::strcmp(row.key, "iMode_TimeDisplay") == 0 ? 2 : 1);
				std::vector<std::string> paths;
				for (const auto& def : HUDElements::Get()) {
					if (std::strcmp(def.id, row.key) == 0) {
						paths.assign(def.paths.begin(), def.paths.end());
					}
				}
				ModeCombo(row.label, "HUDElements", row.key, fallback, paths);
			}
			DrawOutline();
			Apply();
		}

		void __stdcall RenderWidgets()
		{
			BeginPage();
			if (model.widgets.empty()) {
				ImGuiMCP::TextWrapped("No widgets found yet. Load a save and open this page again.");
			}
			for (const auto& [key, widget] : model.widgets) {
				ModeCombo(widget.name.c_str(), "Widgets", key, Settings::kImmersive, widget.paths);
			}
			DrawOutline();
			Apply();
		}

		void __stdcall RenderBars()
		{
			BeginPage();
			ImGuiMCP::TextWrapped(
				"Bars drawn by SKSE plugins. Ignored = ImmersiveHUD leaves them alone. Immersive = they follow the toggle key. "
				"Each mod keeps its own position, size and look on its own page; this only decides when you see it.");
			ImGuiMCP::Separator();
			bool any = false;
			for (const auto& def : ExternalBars::kDefs) {
				if (!GetModuleHandleA(def.dll)) {
					continue;
				}
				any = true;
				ModeCombo(def.label, "SurvivalBars", std::string("iMode_") + def.id, Settings::kIgnored);
			}
			if (!any) {
				ImGuiMCP::TextWrapped("None of Frostfall 2026, Last Seed 2026 or Disease Widget is loaded.");
			}
			Apply();
		}
	}

	void Register()
	{
		if (!SKSEMenuFramework::IsInstalled()) {
			logger::info("SKSE Menu Framework not found: settings stay in the MCM only");
			return;
		}
		SKSEMenuFramework::SetSection("ImmersiveHUD");
		SKSEMenuFramework::AddSectionItem("General", RenderGeneral);
		SKSEMenuFramework::AddSectionItem("HUD Elements", RenderElements);
		SKSEMenuFramework::AddSectionItem("Widgets", RenderWidgets);
		SKSEMenuFramework::AddSectionItem("Survival Bars", RenderBars);
		SKSEMenuFramework::AddInputEvent(OnInput);  // intentionally never freed
		logger::info("SKSE Menu Framework pages registered");
	}
}
