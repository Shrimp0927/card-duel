#pragma once
#include <string>
namespace raylib
{
#include "raylib.h"
}

namespace Render
{
	class Card
	{
	private:
		static constexpr float move_speed = 10.0f;
		static constexpr float lift_speed = 18.0f;
		static constexpr float flip_duration = 0.3f;
		static constexpr float lift_height = 10.0f;
		static constexpr float lift_scale = 0.08f;
		static constexpr float dim_speed = 12.0f;
		static constexpr float dim_alpha = 150.0f;
		static constexpr float roundness = 0.18f;
		static constexpr int segments = 8;

		raylib::Vector2 position = {0.0f, 0.0f};
		raylib::Vector2 target_position = {0.0f, 0.0f};
		float rotation = 0.0f;
		float target_rotation = 0.0f;
		float move_delay = 0.0f;
		float flip = 0.0f;
		float target_flip = 0.0f;
		float flip_delay = 0.0f;
		float lift = 0.0f;
		float target_lift = 0.0f;
		float dim = 0.0f;
		float target_dim = 0.0f;
		std::string corner_label;
		std::string center_label;
		raylib::Color accent = {70, 90, 160, 255};

		void draw_shadow() const;
		void draw_back() const;
		void draw_face() const;

	public:
		static constexpr float width = 60.0f;
		static constexpr float height = 84.0f;

		Card() = default;
		void set_face(const std::string &corner_label, const std::string &center_label, raylib::Color accent);
		void place(raylib::Vector2 position, float rotation, bool face_up);
		void move_to(raylib::Vector2 position, float rotation, float delay);
		void flip_to(bool face_up, float delay);
		void lift_to(bool lifted);
		// Fades a dark overlay over the card, e.g. to show it can't be clicked right now.
		void dim_to(bool dimmed);
		bool contains(raylib::Vector2 point) const;
		raylib::Vector2 get_position() const;
		void update(float delta_time);
		void draw() const;
	};
};
