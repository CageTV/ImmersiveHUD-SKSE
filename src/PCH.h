#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include "RE/Skyrim.h"
#include "SKSE/API.h"
#include "SKSE/SKSE.h"

#include <ClibUtil/simpleIni.hpp>
#include <ClibUtil/distribution.hpp>
#ifdef IHUD_NG
// the clib-util in the ng build has no singleton.hpp
namespace clib_util::singleton
{
	template <class T>
	class ISingleton
	{
	public:
		static T* GetSingleton()
		{
			static T singleton;
			return std::addressof(singleton);
		}

		ISingleton(const ISingleton&) = delete;
		ISingleton(ISingleton&&) = delete;
		ISingleton& operator=(const ISingleton&) = delete;
		ISingleton& operator=(ISingleton&&) = delete;

	protected:
		ISingleton() = default;
		~ISingleton() = default;
	};
}
#else
#include <ClibUtil/singleton.hpp>
#endif
#include <ClibUtil/string.hpp>
#include <spdlog/sinks/basic_file_sink.h>

#include <numbers>
#include <unordered_set>
#include <nlohmann/json.hpp>

#define DLLEXPORT __declspec(dllexport)

namespace logger = SKSE::log;
namespace string = clib_util::string;
namespace dist = clib_util::distribution;
namespace fs = std::filesystem;

using namespace std::literals;
using namespace clib_util::singleton;
using json = nlohmann::json;

namespace stl
{
	using namespace SKSE::stl;

	template <class T>
	void write_thunk_call(std::uintptr_t a_src)
	{
		SKSE::AllocTrampoline(14);
		auto& trampoline = SKSE::GetTrampoline();
		T::func = trampoline.write_call<5>(a_src, T::thunk);
	}

	template <class F, class T>
	void write_vfunc()
	{
		REL::Relocation<std::uintptr_t> vtbl{ F::VTABLE[0] };
		T::func = vtbl.write_vfunc(T::size, T::thunk);
	}
}

#ifdef SKYRIM_AE
#	define OFFSET(se, ae) ae
#else
#	define OFFSET(se, ae) se
#endif

#ifdef IHUD_NG
// ng build (alandtse CommonLibSSE-NG): the plugin version comes from ng.cmake, not cmake/Version.h.in
namespace Version
{
	inline constexpr std::size_t MAJOR = 3;
	inline constexpr auto NAME = "3.2.6"sv;  // keep in sync with VERSION in ng.cmake
	inline constexpr auto PROJECT = "ImmersiveHUD"sv;
}
#else
#include "Version.h"
#endif
