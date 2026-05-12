#include "cache.h"
#include <thread>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <game/game.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <gamesupport/gamesupport.h>
//#include <gamesupport/BadBusiness/badbusiness_cache.h>
//#include <gamesupport/PhantomForces/phantomforces_cache.h>

void cache::run()
{
	while (true)
	{
		std::vector<cache::entity_t> temp_cache;

		rbx::instance_t workspace = game::datamodel.find_first_child_by_class("Workspace");
		if (workspace.address != 0)
		{
			game::workspace = workspace;
			game::camera = memory->read<std::uint64_t>(workspace.address + Offsets::Workspace::CurrentCamera);
		}

		cache::entity_t local_entity{};

		const std::uint64_t game_id = game::datamodel.address ? memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::GameId) : 0ULL;
		const std::uint64_t place_id = game::datamodel.address ? memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::PlaceId) : 0ULL;
		const auto detection = gamesupport::detect(game_id, place_id);

		bool used_custom_cache = false;
		game::is_phantom_forces = (detection.key == gamesupport::GameKey::PhantomForces);
		if (game::is_phantom_forces)
		{
			if (!game::players.address || !game::workspace.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			rbx::player_t local_player_obj{ memory->read<std::uint64_t>(game::players.address + Offsets::Player::LocalPlayer) };
			std::string local_player_name;
			if (local_player_obj.address != 0)
				local_player_name = local_player_obj.get_name();

			// PF doesn't use Roblox's Team system (Player.Team is always null).
			// Use Player.TeamColor (BrickColor int) to identify teams instead.
			std::unordered_map<std::string, int> player_teamcolor_map;
			int local_team_color = -1;
			{
				std::vector<rbx::player_t> service_players = game::players.get_children<rbx::player_t>();
				for (rbx::player_t& sp : service_players)
				{
					std::string pname = sp.get_name();
					int tc = memory->read<int>(sp.address + Offsets::Player::TeamColor);
					if (!pname.empty())
						player_teamcolor_map[pname] = tc;
				}
				if (local_player_obj.address != 0)
					local_team_color = memory->read<int>(local_player_obj.address + Offsets::Player::TeamColor);
			}

			// PF: Workspace.Players -> 2 team folders -> player models
			rbx::instance_t pf_players_folder = game::workspace.find_first_child("Players");

			if (pf_players_folder.address != 0)
			{
				std::vector<rbx::instance_t> team_folders = pf_players_folder.get_children();

				for (rbx::instance_t& team_folder : team_folders)
				{
					std::vector<rbx::instance_t> player_models = team_folder.get_children();

					for (rbx::instance_t& model : player_models)
					{
						cache::entity_t entity{};
						entity.instance = { model.address };
						entity.health = 100.f;
						entity.max_health = 100.f;

						std::vector<rbx::instance_t> parts = model.get_children();
						int limb_index = 0;

						for (rbx::instance_t& part : parts)
						{
							std::string part_class = part.get_class_name();
							if (part_class.find("Part") == std::string::npos)
								continue;

							rbx::instance_t billboard = part.find_first_child_by_class("BillboardGui");
							if (billboard.address != 0)
							{
								rbx::instance_t text_label = billboard.find_first_child_by_class("TextLabel");
								if (text_label.address != 0)
								{
									entity.name = memory->read_string(text_label.address + Offsets::GuiObject::Text);
									entity.display_name = entity.name;
								}
								entity.parts["Head"] = rbx::part_t(part.address);
								continue;
							}

							rbx::instance_t spotlight = part.find_first_child_by_class("SpotLight");
							if (spotlight.address != 0)
							{
								entity.parts["HumanoidRootPart"] = rbx::part_t(part.address);
								entity.parts["UpperTorso"] = rbx::part_t(part.address);
								continue;
							}

							{
								static const char* limb_names[] = {
									"LeftUpperArm", "RightUpperArm",
									"LeftUpperLeg", "RightUpperLeg",
									"LowerTorso"
								};
								if (limb_index < 5)
									entity.parts[limb_names[limb_index]] = rbx::part_t(part.address);
								limb_index++;
							}
						}

						if (entity.parts.find("Head") == entity.parts.end() ||
							entity.parts.find("HumanoidRootPart") == entity.parts.end())
							continue;

						if (entity.name.empty())
							continue;

						// Look up TeamColor from Players service by name
						auto tc_it = player_teamcolor_map.find(entity.name);
						if (tc_it != player_teamcolor_map.end())
							entity.team = static_cast<std::uint64_t>(tc_it->second);
						else
							entity.team = team_folder.address; // fallback to folder address

						entity.rig_type = 1;

						// PF has no real Humanoid object - don't set a fake one
						// (setting torso address as humanoid breaks is_jumping/state checks)
						entity.humanoid = { 0 };

						temp_cache.push_back(entity);
					}
				}
			}

			// Set local player team from TeamColor
			if (local_player_obj.address != 0)
			{
				local_entity.name = local_player_name;
				local_entity.instance = { local_player_obj.address };
				local_entity.team = (local_team_color >= 0) ? static_cast<std::uint64_t>(local_team_color) : 0;
			}

			used_custom_cache = true;
		}

		if (!used_custom_cache)
		{
			// Re-resolve players if address is stale (teleport/rejoin)
			if (!game::players.address && game::datamodel.address)
			{
				game::players = game::datamodel.find_first_child_by_class("Players");
				if (game::players.address)
				{
					game::local_player = memory->read<rbx::instance_t>(game::players.address + Offsets::Player::LocalPlayer);
					if (game::local_player.address)
					{
						rbx::player_t lp_obj = { game::local_player.address };
						game::local_character = { lp_obj.get_model_instance().address };
					}
				}
			}

			if (!game::players.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			std::vector<rbx::player_t> players = game::players.get_children<rbx::player_t>();

			// If players list is empty, datamodel might have changed — re-resolve
			if (players.empty() && game::datamodel.address)
			{
				game::players = game::datamodel.find_first_child_by_class("Players");
				if (game::players.address)
					players = game::players.get_children<rbx::player_t>();
			}

			rbx::player_t local_player_obj{ memory->read<std::uint64_t>(game::players.address + Offsets::Player::LocalPlayer) };

			for (rbx::player_t& player : players)
			{
				cache::entity_t entity{};

				entity.instance = { player.address };
				entity.name = player.get_name();
				entity.display_name = player.get_display_name();
				entity.team = memory->read<std::uint64_t>(player.address + Offsets::Player::Team);

				rbx::model_instance_t model_instance = player.get_model_instance();

				if (model_instance.address != 0)
				{
					std::vector<rbx::instance_t> children = model_instance.get_children();
					for (rbx::instance_t& child : children)
					{
						std::string child_name = child.get_name();
						std::string child_class = child.get_class_name();

						if (child_class.find("Part") != std::string::npos)
						{
							entity.parts[child_name] = rbx::part_t(child.address);
						}
						else if (child_class == "Humanoid")
						{
							entity.humanoid = { child.address };
						}
						else if (child_class == "Tool")
						{
							entity.tool_name = child_name;
						}
						else if (child_name == "BodyEffects")
						{
							static std::vector<const char*> armor_candidates = { "Armor", "Armour", "Defense", "Defence" };
							for (const char* nm : armor_candidates)
							{
								rbx::instance_t armor_node = child.find_first_child(nm);
								if (armor_node.address == 0)
									continue;

								try {
									entity.armor_value = memory->read<int>(armor_node.address + Offsets::Misc::Value);
								} catch (...) {
									try {
										entity.armor_value = static_cast<int>(memory->read<double>(armor_node.address + Offsets::Misc::Value));
									} catch (...) {}
								}
								if (entity.armor_value >= 0) {
									entity.armor_percent = std::clamp(entity.armor_value / 100.0f, 0.0f, 1.0f);
									break;
								}
							}
						}
					}
				}

				if (entity.humanoid.address != 0)
				{
					entity.rig_type = entity.humanoid.get_rig_type();
					entity.health = memory->read<float>(entity.humanoid.address + Offsets::Humanoid::Health);
					entity.max_health = memory->read<float>(entity.humanoid.address + Offsets::Humanoid::MaxHealth);
				}

				if (local_player_obj.address != 0 && player.address == local_player_obj.address)
				{
					local_entity = entity;
				}

				temp_cache.push_back(entity);
			}
		}

		{
			std::lock_guard<std::mutex> lock(mtx);
			cached_players = std::move(temp_cache);
			// For PF: only persist old local player when cache is empty (dead/loading).
			// If cache has entities but local wasn't found, reset — teams may have changed.
			if (local_entity.instance.address != 0)
				cached_local_player = local_entity;
			else if (!used_custom_cache || !cached_players.empty())
				cached_local_player = local_entity;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}
