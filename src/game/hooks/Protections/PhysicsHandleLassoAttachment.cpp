#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/pointers/Pointers.hpp"

#include <chrono>

namespace
{
	static std::chrono::steady_clock::time_point g_LastLassoNotify{};
}

namespace YimMenu::Hooks
{
	void Protections::PhysicsHandleLassoAttachment(void* inst, void* attachment)
	{
		if (!inst || !attachment)
		{
			auto now = std::chrono::steady_clock::now();
			if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastLassoNotify).count() >= 3)
			{
				g_LastLassoNotify = now;
				Notifications::Show("Protecoes", "Bloqueado crash de laco invalido", NotificationType::Warning);
			}
			return;
		}

		return BaseHook::Get<Protections::PhysicsHandleLassoAttachment, DetourHook<decltype(&Protections::PhysicsHandleLassoAttachment)>>()
		    ->Original()(inst, attachment);
	}
}
