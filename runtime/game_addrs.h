/* Addresses in the game's code and data that the runtime uses. The values come from
 * games/dqiv/<version>/addrs.txt (tools/gen_addrs.py writes build/gen/game_addrs.c), so the
 * runtime's own C names no address. Each line here must be in every addrs.txt. */
#pragma once
#include <stdint.h>

extern const uint32_t ga_party_status;
extern const uint32_t ga_party_item_sack;
extern const uint32_t ga_story_status;
extern const uint32_t ga_stage_status;
extern const uint32_t ga_area_flags;
extern const uint32_t ga_local_flags;
extern const uint32_t ga_global_flags;
extern const uint32_t ga_global_dq4;
extern const uint32_t ga_henge_manager;

extern const uint32_t ga_fn_party_normal_mode;
extern const uint32_t ga_fn_party_player_mode;
extern const uint32_t ga_fn_party_count;
extern const uint32_t ga_fn_party_member;
extern const uint32_t ga_fn_party_player_index;
extern const uint32_t ga_fn_party_sort_index;
extern const uint32_t ga_fn_party_outside;
extern const uint32_t ga_fn_party_carriage_on;
extern const uint32_t ga_fn_is_dead;
extern const uint32_t ga_fn_has_item;
extern const uint32_t ga_fn_random;
extern const uint32_t ga_fn_game_part;
extern const uint32_t ga_fn_town_stage;
extern const uint32_t ga_fn_town_is_rozari;
extern const uint32_t ga_fn_henge_is_monster;
extern const uint32_t ga_fn_party_add;           /* (tests) PartyStatus::add(member) */
extern const uint32_t ga_fn_party_outside_count; /* PartyStatus::getCarriageOutCount */
extern const uint32_t ga_global_status;
extern const uint32_t ga_pad;
extern const uint32_t ga_input_permit_ptr;
extern const uint32_t ga_global_fade;
extern const uint32_t ga_fn_pad_edge;
extern const uint32_t ga_fn_encount;
extern const uint32_t ga_fn_is_encounted;
extern const uint32_t ga_fn_player_locked;
extern const uint32_t ga_fn_fade_done;
extern const uint32_t ga_fn_go_next;
extern const uint32_t ga_counter_info;
extern const uint32_t ga_msg_sound_cur;
extern const uint32_t ga_msg_sound_queue;
