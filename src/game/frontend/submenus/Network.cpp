#include "Network.hpp"

#include "Network/Voice.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/HotkeySystem.hpp"
#include "core/commands/LoopedCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/PlayerDatabase.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/ScriptMgr.hpp"
#include "game/backend/Self.hpp"
#include "game/frontend/items/Items.hpp"
#include "game/pointers/Pointers.hpp"
#include "game/rdr/Enums.hpp"
#include "game/rdr/Natives.hpp"
#include "util/Chat.hpp"
#include "util/Storage/Spoofing.hpp"
#include "util/teleport.hpp"
#include "Self.hpp"
#include "game/rdr/Packet.hpp"

#include <map>
#include <network/rlGamerHandle.hpp>
#include <network/CNetworkScSession.hpp>
#include <network/snConnectToPeerTask.hpp>
#include <rage/rlTaskStatus.hpp>
#include <network/CNetworkPlayerMgr.hpp>
#include <network/netEncryption.hpp>
#include <ranges>
#include <string>

namespace rage
{
	class rlQueryPresenceAttributesContext
	{
	public:
		char m_presence_attribute_key[64]; //0x0000
		union {
			char m_presence_attribute_string_value[256]; //0x0040
			uint64_t m_presence_attribute_int_value;
		};
		uint32_t m_presence_attibute_type; //0x0140
		char pad_0144[4];                  //0x0144
	};                                     //Size: 0x0148
	static_assert(sizeof(rlQueryPresenceAttributesContext) == 0x148);

	struct rlScTaskStatus
	{
		void* pad  = 0;
		int status = 0;
		int unk    = 0;
	};
}

namespace YimMenu::Submenus
{
	std::shared_ptr<persistent_player> current_player;
	static char search[64];
	static char name_buf[32];
	static char new_player_name_buf[32];
	static uint64_t new_player_rid;
	static bool show_player_editor = false;
	static bool show_new_player    = true;

	void draw_player_db_entry(std::shared_ptr<persistent_player> player, const std::string& lower_search)
	{
		std::string name = player->name;
		std::transform(name.begin(), name.end(), name.begin(), ::tolower);

		if (lower_search.empty() || name.find(lower_search) != std::string::npos)
		{
			ImGui::PushID(player->rid);

			if (ImGui::Selectable(player->name.c_str(), player == g_PlayerDatabase->GetSelected()))
			{
				g_PlayerDatabase->SetSelected(player);
				current_player = player;
				strncpy(name_buf, current_player->name.data(), sizeof(name_buf));
				show_new_player    = false;
				show_player_editor = true;
			}

			ImGui::PopID();
		}
	}

	Network::Network() :
	    Submenu::Submenu("Rede")
	{
		auto session              = std::make_shared<Category>("Sessao");
		auto spoofing             = std::make_shared<Category>("Camuflagem");
		auto database             = std::make_shared<Category>("Banco de Jogadores");
		auto sessionSwitcherGroup = std::make_shared<Group>("Trocar Sessao");
		auto teleportGroup        = std::make_shared<Group>("Teleporte");
		auto toxicGroup           = std::make_shared<Group>("Toxico");
		auto miscGroup            = std::make_shared<Group>("Extras");
		auto infoSpoofingGroup    = std::make_shared<Group>("Camuflar Dados");
		auto blipSpoofingGroup    = std::make_shared<Group>("Camuflar Icone");
		auto sessionSpoofingGroup = std::make_shared<Group>("Camuflar Sessao");

		sessionSwitcherGroup->AddItem(std::make_shared<Vector3CommandItem>("newsessionpos"_J));
		sessionSwitcherGroup->AddItem(std::make_shared<BoolCommandItem>("newsessionposse"_J, "Levar Bando na Nova Sessao"));
		sessionSwitcherGroup->AddItem(std::make_shared<CommandItem>("newsession"_J, "Trocar de Sessao"));

		teleportGroup->AddItem(std::make_shared<CommandItem>("bringall"_J, "Trazer Todos"));
		teleportGroup->AddItem(std::make_shared<CommandItem>("tpalltowaypoint"_J, "Teleportar Todos ao Marcador"));
		teleportGroup->AddItem(std::make_shared<CommandItem>("tpalltojail"_J, "Teleportar Todos para Prisao"));

		toxicGroup->AddItem(std::make_shared<CommandItem>("explodeall"_J, "Explodir Todos"));
		toxicGroup->AddItem(std::make_shared<CommandItem>("maxhonorall"_J, "Honra Maxima para Todos"));
		toxicGroup->AddItem(std::make_shared<CommandItem>("minhonorall"_J, "Honra Minima para Todos"));

		miscGroup->AddItem(std::make_shared<BoolCommandItem>("revealall"_J, "Revelar Todos no Mapa"));
		miscGroup->AddItem(std::make_shared<BoolCommandItem>("disableshopunavailable"_J, "Desbloquear Lojas Indisponiveis"));
		miscGroup->AddItem(std::make_shared<BoolCommandItem>("disablecampshopunavailable"_J, "Desbloquear Loja do Acampamento"));
		miscGroup->AddItem(std::make_shared<BoolCommandItem>("disablecampraids"_J, "Desativar Ataques ao Acampamento"));

		miscGroup->AddItem(std::make_shared<BoolCommandItem>("blockalltelemetry"_J, "Bloquear Telemetria"));
		miscGroup->AddItem(std::make_shared<BoolCommandItem>("locklobby"_J, "Travar Sessao"));

		session->AddItem(sessionSwitcherGroup);
		session->AddItem(teleportGroup);
		session->AddItem(toxicGroup);
		session->AddItem(miscGroup);

		spoofing->AddItem(std::make_shared<BoolCommandItem>("hidegod"_J, "Ocultar Modo Deus"));
		spoofing->AddItem(std::make_shared<BoolCommandItem>("hidespectate"_J, "Ocultar Espectador"));

		database->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::SetNextItemWidth(300.f);
			ImGui::PushID(3);
			ImGui::InputText("Nome do Jogador", search, sizeof(search));
			ImGui::PopID();

			if (ImGui::BeginListBox("###players", {180, static_cast<float>(*Pointers.ScreenResY - 400 - 38 * 4)}))
			{
				auto& item_arr = g_PlayerDatabase->GetAllPlayers();
				if (item_arr.size() > 0)
				{
					std::string lower_search = search;
					std::transform(lower_search.begin(), lower_search.end(), lower_search.begin(), ::tolower);

					for (auto& player : item_arr)
					{
						draw_player_db_entry(player.second, lower_search);
					}
				}
				else
				{
					ImGui::Text("Nenhum jogador encontrado!");
				}

				ImGui::EndListBox();
			}
			if (auto selected = g_PlayerDatabase->GetSelected() && show_player_editor)
			{
				ImGui::PushID(1);
				ImGui::SameLine();
				if (ImGui::BeginChild("###selected_player", {500, static_cast<float>(*Pointers.ScreenResY - 388 - 38 * 4)}, false, ImGuiWindowFlags_NoBackground))
				{
					if (ImGui::InputText("Nome", name_buf, sizeof(name_buf)))
					{
						current_player->name = name_buf;
						g_PlayerDatabase->Save();
					}

					if (ImGui::InputScalar("RID", ImGuiDataType_S64, &current_player->rid)
					    || ImGui::Checkbox("Eh Modder", &current_player->is_modder)
					    || ImGui::Checkbox("Confiavel", &current_player->trust)
					    || ImGui::Checkbox("Bloquear Entrada", &current_player->block_join))
					{
						g_PlayerDatabase->Save();
					}

					if (!current_player->infractions.empty())
					{
						ImGui::Text("Infracoes");

						std::unordered_map<int, int /*count*/> count_map;

						for (const auto& item : current_player->infractions)
						{
							count_map[item]++;
						}

						for (const auto& pair : count_map)
						{
							ImGui::BulletText(std::string(g_PlayerDatabase->ConvertDetectionToDescription(Detection(pair.first)))
							                      .append(" - ")
							                      .append("x")
							                      .append(std::to_string(pair.second))
							                      .c_str());
						}
					}

					if (ImGui::Button("Excluir Jogador"))
					{
						g_PlayerDatabase->RemoveRID(current_player->rid);
					}

					if (ImGui::Button("Ocultar Editor"))
					{
						show_player_editor = false;
						show_new_player    = true;
					}
					ImGui::PopID();
				}
			}
			if (show_new_player)
			{
				ImGui::PushID(2);
				ImGui::NewLine();
				ImGui::InputText("Nome do Jogador", new_player_name_buf, sizeof(new_player_name_buf));
				ImGui::InputScalar("RID", ImGuiDataType_U64, &new_player_rid);
				if (ImGui::Button("Adicionar"))
				{
					current_player = g_PlayerDatabase->GetOrCreatePlayer(new_player_rid, new_player_name_buf);
					memset(new_player_name_buf, 0, sizeof(new_player_name_buf));
				}
				ImGui::PopID();
			}
		}));
		static std::string nameBuf, colorBuf = "";
		static const char* iconBuf = "";
		infoSpoofingGroup->AddItem(std::make_shared<ImGuiItem>([=] {
			static std::map<std::string, std::string> colors = {{"", "Nenhum"}, {"~e~", "Vermelho"}, {"~f~", "Branco Suave"}, {"~p~", "Branco"}, {"~o~", "Amarelo"}, {"~q~", "Branco Puro"}, {"~d~", "Laranja"}, {"~m~", "Cinza Claro"}, {"~t~", "Cinza"}, {"~v~", "Preto"}, {"~pa~", "Azul"}, {"~t1~", "Roxo"}, {"~t2~", "Laranja 2"}, {"~t3~", "Ciano"}, {"~t4~", "Amarelo Claro"}, {"~t5~", "Rosa"}, {"~t6~", "Verde"}, {"~t7~", "Azul Escuro"}};
			static std::map<const char*, std::string> icons = {{"", "Nenhum"}, {(const char*)u8"\u2211", "Icone Rockstar"}};
			ImGui::Text("Os dados camuflados nao aparecem para voce, apenas ao entrar em\numa nova sessao ou quando outro jogador entrar na sua");

			ImGui::Text("Nome");
			ImGui::Checkbox("Camuflar Nome", &g_SpoofingStorage.spoofName);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Altera o nome exibido para outros jogadores");

			if (ImGui::BeginCombo("Prefixo de Cor", colors[colorBuf].c_str()))
			{
				for (auto& [code, translation] : colors)
				{
					if (ImGui::Selectable(translation.c_str(), code == colorBuf))
					{
						colorBuf = code;
					}
				}
				ImGui::EndCombo();
			}

			if (ImGui::BeginCombo("Prefixo de Icone", icons[iconBuf].c_str()))
			{
				for (auto& [icon, translation] : icons)
				{
					if (ImGui::Selectable(translation.c_str(), icon == iconBuf))
					{
						iconBuf = icon;
					}
				}
				ImGui::EndCombo();
			}

			InputTextWithHint("Nome Camuflado", "Digite o nome falso", &nameBuf).Draw();
			if (ImGui::Button("Definir Nome Camuflado"))
			{
				std::string concatName        = std::string(colorBuf) + std::string(iconBuf) + nameBuf;
				g_SpoofingStorage.spoofedName = concatName;
			}
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Atualiza seu nome camuflado");

			ImGui::Text("Endereco IP");
			ImGui::Checkbox("Camuflar IP", &g_SpoofingStorage.spoofIP);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Camufla seu endereco IP");

			ImGui::DragInt4("##ip_fields", g_SpoofingStorage.spoofedIP.data(), 0, 255);

			ImGui::Text("Rockstar ID");
			ImGui::Checkbox("Camuflar RID", &g_SpoofingStorage.spoofRID);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Camufla seu Rockstar ID");

			ImGui::InputScalar("##rockstar_id_input", ImGuiDataType_U64, &g_SpoofingStorage.spoofedRID);
		}));

		blipSpoofingGroup->AddItem(std::make_shared<BoolCommandItem>("spoofblip"_J, "Camuflar Icone no Mapa"));
		blipSpoofingGroup->AddItem(std::make_shared<ConditionalItem>("spoofblip"_J, std::make_shared<ListCommandItem>("blipsprite"_J, "Icone no Mapa")));
		blipSpoofingGroup->AddItem(std::make_shared<BoolCommandItem>("spoofprimaryicon"_J, "Camuflar Icone Principal"));
		blipSpoofingGroup->AddItem(std::make_shared<ConditionalItem>("spoofprimaryicon"_J, std::make_shared<ListCommandItem>("primaryicon"_J, "Icone##primary")));
		blipSpoofingGroup->AddItem(std::make_shared<BoolCommandItem>("spoofsecondaryicon"_J, "Camuflar Icone Secundario"));
		blipSpoofingGroup->AddItem(std::make_shared<ConditionalItem>("spoofsecondaryicon"_J, std::make_shared<ListCommandItem>("secondaryicon"_J, "Icone##secondary")));

		auto discriminatorGroup = std::make_shared<Group>("", 1);
		sessionSpoofingGroup->AddItem(std::make_shared<BoolCommandItem>("spoofdiscriminator"_J, "Camuflar Discriminador"));
		discriminatorGroup->AddItem(std::make_shared<IntCommandItem>("discriminator"_J, "Discriminador"));
		discriminatorGroup->AddItem(std::make_shared<CommandItem>("copydiscriminator"_J, "Copiar Atual"));
		sessionSpoofingGroup->AddItem(std::make_shared<ConditionalItem>("spoofdiscriminator"_J, std::move(discriminatorGroup)));

		spoofing->AddItem(infoSpoofingGroup);
		spoofing->AddItem(blipSpoofingGroup);
		spoofing->AddItem(sessionSpoofingGroup);

		auto voice = BuildVoiceMenu();

		AddCategory(std::move(session));
		AddCategory(std::move(spoofing));
		AddCategory(std::move(voice));
		AddCategory(std::move(database));
	}
}
