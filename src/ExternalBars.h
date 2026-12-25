#pragma once

// Bars drawn by other SKSE plugins through SKSE Menu Framework (ImmersiveHUD cannot see them as Scaleform widgets).
// Each of those plugins asks IHUD_GetAlpha(id) every frame and multiplies its own opacity by the answer.
namespace ExternalBars
{
	struct Def
	{
		const char* id;    // what the plugin asks for; also the INI key "iMode_<id>" in [SurvivalBars]
		const char* label;
		const char* dll;
	};

	inline constexpr std::array<Def, 3> kDefs{ {
		{ "frostfall", "Frostfall bars", "Frostfall.dll" },
		{ "lastseed", "Last Seed bars", "LastSeed.dll" },
		{ "diseasewidget", "Disease Widget", "DiseaseWidget.dll" },
	} };

	inline std::array<std::atomic<float>, kDefs.size()> alphas{ 1.0f, 1.0f, 1.0f };
}
