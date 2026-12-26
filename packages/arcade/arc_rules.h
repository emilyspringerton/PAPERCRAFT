/* arc_rules.h -- ARCADE's decisions, all PARENA (stdlib/papercraft/arcade_*_mod.prn, generated into packages/simulation). */
#ifndef ARC_RULES_H
#define ARC_RULES_H
/* arcade_move_mod */
int   pc_arc_tick_ms(void);
float pc_arc_friction_scale(float speed, int ground, int crouch);
float pc_arc_wish_speed(float push, float speed, int ground, int crouch);
float pc_arc_push(float wish, float current);
float pc_arc_gravity(int jump);
float pc_arc_jump_speed(void);
float pc_arc_half_width(void);
float pc_arc_height(int crouch);
float pc_arc_eye(int crouch);
float pc_arc_fall_y(void);
int   pc_arc_contact(float before_y, float tall, float bottom, float top, float dx, float dz, float w, float d);
/* arcade_weapon_mod */
int   pc_arw_flag(void);
int   pc_arw_count(void);
int   pc_arw_damage(int w);
int   pc_arw_pellets(int w);
int   pc_arw_cooldown(int w);
float pc_arw_spread(int w);
int   pc_arw_ammo_max(int w);
float pc_arw_range(int w);
int   pc_arw_reload_ticks(int left);
int   pc_arw_automatic(int w);
int   pc_arw_in_hand(int wanted, int now, int carrying);
float pc_arw_zoom(int w);
float pc_arw_body_radius(void);
float pc_arw_body_y(int crouch);
float pc_arw_head_radius(void);
float pc_arw_head_y(int crouch);
int   pc_arw_hurt(int damage, int head, int shield, int protected_ticks, int friendly);
int   pc_arw_shield_after(int shield, int hurt);
int   pc_arw_health_after(int health, int shield, int hurt);
int   pc_arw_health_max(void);
int   pc_arw_shield_max(void);
int   pc_arw_shield_delay(void);
int   pc_arw_shield_next(int shield, int delay);
int   pc_arw_respawn_ticks(void);
int   pc_arw_protect_ticks(void);
int   pc_arw_rewind_ticks(int asked);
/* arcade_ctf_mod */
int   pc_ctf_touch(int flag_team, int team, int state, float dist_sq, float dy);
int   pc_ctf_captures(int carrying, int own_state, float dist_sq, float dy);
int   pc_ctf_drop_ticks(void);
int   pc_ctf_score_limit(void);
int   pc_ctf_match_ticks(void);
int   pc_ctf_break_ticks(void);
int   pc_ctf_result(int red, int blue, int ticks_left);
int   pc_ctf_map_count(void);
int   pc_ctf_next_map(int map);
int   pc_ctf_team_for_join(int reds, int blues, int red_score, int blue_score);
int   pc_ctf_bots_for_team(int people, int others);
/* arcade_map_mod */
int   pc_map_box_count(int map);
float pc_map_box(int map, int i, int k);
float pc_map_flag(int map, int team, int k);
int   pc_map_spawn_count(void);
float pc_map_spawn(int map, int team, int nr, int k);
/* arcade_bot_mod */
int   pc_bot_goal(int nr, int carrying, int ours, int theirs);
int   pc_bot_weapon(float dist, int nr);
float pc_bot_sight(void);
int   pc_bot_reaction_ticks(int nr);
float pc_bot_turn(float off);
float pc_bot_error(float dist, float speed);
int   pc_bot_fires(float off, int seen_ticks, int nr);
int   pc_bot_strafes(int carrying, float dist);
#endif
