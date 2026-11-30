#include "card.hpp"
#include <algorithm>
#include <cmath>
namespace raylib
{
#include "rlgl.h"
}

void Render::Card::set_face(const std::string &corner_label, const std::string &center_label, raylib::Color accent)
{
	this->corner_label = corner_label;
	this->center_label = center_label;
	this->accent = accent;
};

void Render::Card::place(raylib::Vector2 position, float rotation, bool face_up)
{
	this->position = position;
	this->target_position = position;
	this->rotation = rotation;
	this->target_rotation = rotation;
	this->move_delay = 0.0f;
	this->flip = face_up ? 1.0f : 0.0f;
	this->target_flip = this->flip;
	this->flip_delay = 0.0f;
	this->lift = 0.0f;
	this->target_lift = 0.0f;
	this->dim = 0.0f;
	this->target_dim = 0.0f;
};

void Render::Card::move_to(raylib::Vector2 position, float rotation, float delay)
{
	this->target_position = position;
	this->target_rotation = rotation;
	this->move_delay = delay;
};

void Render::Card::flip_to(bool face_up, float delay)
{
	this->target_flip = face_up ? 1.0f : 0.0f;
	this->flip_delay = delay;
};

void Render::Card::lift_to(bool lifted)
{
	this->target_lift = lifted ? 1.0f : 0.0f;
};

void Render::Card::dim_to(bool dimmed)
{
	this->target_dim = dimmed ? 1.0f : 0.0f;
};

bool Render::Card::contains(raylib::Vector2 point) const
{
	const raylib::Rectangle bounds = {
		this->position.x - width / 2.0f,
		this->position.y - height / 2.0f,
		width,
		height,
	};

	return raylib::CheckCollisionPointRec(point, bounds);
};

raylib::Vector2 Render::Card::get_position() const
{
	return this->position;
};

void Render::Card::update(float delta_time)
{
	if (this->move_delay > 0.0f)
	{
		this->move_delay -= delta_time;
	}
	else
	{
		const float move_blend = 1.0f - std::exp(-move_speed * delta_time);
		this->position.x += (this->target_position.x - this->position.x) * move_blend;
		this->position.y += (this->target_position.y - this->position.y) * move_blend;
		this->rotation += (this->target_rotation - this->rotation) * move_blend;
	};

	if (this->flip_delay > 0.0f)
	{
		this->flip_delay -= delta_time;
	}
	else
	{
		const float flip_step = delta_time / flip_duration;
		this->flip += std::clamp(this->target_flip - this->flip, -flip_step, flip_step);
	};

	const float lift_blend = 1.0f - std::exp(-lift_speed * delta_time);
	this->lift += (this->target_lift - this->lift) * lift_blend;

	const float dim_blend = 1.0f - std::exp(-dim_speed * delta_time);
	this->dim += (this->target_dim - this->dim) * dim_blend;
};

void Render::Card::draw_shadow() const
{
	const raylib::Color shadow_color = {0, 0, 0, 70};
	const raylib::Rectangle body = {-width / 2.0f, -height / 2.0f, width, height};

	raylib::DrawRectangleRounded(body, roundness, segments, shadow_color);
};

void Render::Card::draw_back() const
{
	const raylib::Color back_color = {150, 40, 50, 255};
	const raylib::Color back_inner = {185, 65, 75, 255};
	const raylib::Color border_color = {240, 235, 225, 255};
	const float inset = 6.0f;
	const raylib::Rectangle body = {-width / 2.0f, -height / 2.0f, width, height};
	const raylib::Rectangle inner = {
		body.x + inset,
		body.y + inset,
		body.width - 2.0f * inset,
		body.height - 2.0f * inset,
	};

	raylib::DrawRectangleRounded(body, roundness, segments, border_color);
	raylib::DrawRectangleRounded(inner, roundness, segments, back_color);
	raylib::DrawRectangleRoundedLinesEx(inner, roundness, segments, 2.0f, back_inner);
};

void Render::Card::draw_face() const
{
	const raylib::Color face_color = {245, 240, 230, 255};
	const raylib::Color border_color = {60, 60, 70, 255};
	const raylib::Rectangle body = {-width / 2.0f, -height / 2.0f, width, height};

	const int corner_font_size = 10;
	const int center_font_size = 30;
	const int center_label_width = raylib::MeasureText(this->center_label.c_str(), center_font_size);

	raylib::DrawRectangleRounded(body, roundness, segments, face_color);
	raylib::DrawRectangleRoundedLinesEx(body, roundness, segments, 1.5f, border_color);
	raylib::DrawText(
		this->corner_label.c_str(),
		static_cast<int>(body.x + 6.0f),
		static_cast<int>(body.y + 6.0f),
		corner_font_size,
		this->accent);
	raylib::DrawText(
		this->center_label.c_str(),
		static_cast<int>(-center_label_width / 2.0f),
		static_cast<int>(-center_font_size / 2.0f),
		center_font_size,
		this->accent);
};

void Render::Card::draw() const
{
	const float turn = std::cos(this->flip * PI);
	const float scale = 1.0f + lift_scale * this->lift;
	const float scale_x = std::abs(turn) * scale;
	const float shadow_offset = 3.0f + lift_height * this->lift;

	raylib::rlPushMatrix();
	raylib::rlTranslatef(this->position.x + shadow_offset, this->position.y + shadow_offset, 0.0f);
	raylib::rlRotatef(this->rotation, 0.0f, 0.0f, 1.0f);
	raylib::rlScalef(scale_x, scale, 1.0f);
	this->draw_shadow();
	raylib::rlPopMatrix();

	raylib::rlPushMatrix();
	raylib::rlTranslatef(this->position.x, this->position.y - lift_height * this->lift, 0.0f);
	raylib::rlRotatef(this->rotation, 0.0f, 0.0f, 1.0f);
	raylib::rlScalef(scale_x, scale, 1.0f);
	if (turn < 0.0f)
	{
		this->draw_face();
	}
	else
	{
		this->draw_back();
	};
	if (this->dim > 0.01f)
	{
		const raylib::Rectangle body = {-width / 2.0f, -height / 2.0f, width, height};
		const raylib::Color overlay = {0, 0, 0, static_cast<unsigned char>(dim_alpha * this->dim)};
		raylib::DrawRectangleRounded(body, roundness, segments, overlay);
	};
	raylib::rlPopMatrix();
};
