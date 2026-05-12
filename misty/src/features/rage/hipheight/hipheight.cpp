#include "hipheight.h"

#include <game/game.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>

#include <thread>
#include <chrono>
#include <mutex>

void rage::hipheight::run()
{
	while (true)
	{
		try
		{
			if (!game::datamodel.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			cache::entity_t local{};
			{
				std::lock_guard<std::mutex> lock(cache::mtx);
				local = cache::cached_local_player;
			}

			if (!local.humanoid.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
				continue;
			}

			if (settings::rage::hipheight::enabled)
			{
				const float height = settings::rage::hipheight::height;

				for (int i = 0; i < 1500; ++i)
				{
					memory->write<float>(local.humanoid.address + Offsets::Humanoid::HipHeight, height);
				}
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		catch (...)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}
}

