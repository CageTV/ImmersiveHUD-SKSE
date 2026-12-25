#include "ExternalBars.h"

// 0 = hidden, 1 = the plugin's own opacity. Unknown ids are left alone.
extern "C" __declspec(dllexport) float IHUD_GetAlpha(const char* a_id)
{
	if (a_id) {
		for (std::size_t i = 0; i < ExternalBars::kDefs.size(); ++i) {
			if (std::strcmp(a_id, ExternalBars::kDefs[i].id) == 0) {
				return ExternalBars::alphas[i].load(std::memory_order_relaxed);
			}
		}
	}
	return 1.0f;
}
