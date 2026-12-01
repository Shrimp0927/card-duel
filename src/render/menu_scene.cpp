// std headers first: raylib is wrapped in `namespace raylib`, and anything it pulls in after
// this point would land inside that namespace.
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "menu_scene.hpp"
namespace raylib
{
#include "rlgl.h"
}

using namespace raylib;

namespace
{
	const Color INK = {26, 16, 22, 255};
	const Color PAPER = {250, 246, 236, 255};
	const Color BRASS = {236, 190, 88, 255};
	const Color CARD_RED = {214, 40, 56, 255};
	const Color CARD_BLACK = {44, 46, 60, 255};

	Color Alpha(Color color, float alpha)
	{
		color.a = static_cast<unsigned char>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
		return color;
	}

	// DrawTriangle wants counter-clockwise points; accept either winding.
	void Triangle(Vector2 a, Vector2 b, Vector2 c, Color color)
	{
		const float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
		if (cross < 0.0f) DrawTriangle(a, b, c, color);
		else DrawTriangle(a, c, b, color);
	}

	void Quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color)
	{
		Triangle(a, b, c, color);
		Triangle(a, c, d, color);
	}

	Vector2 At(Vector2 c, float s, float x, float y) { return {c.x + x * s, c.y + y * s}; }

	// ---- suit symbols, `s` is half their height ------------------------------------------------

	void Diamond(Vector2 c, float s, Color color)
	{
		Triangle(At(c, s, 0, -1), At(c, s, -0.7f, 0), At(c, s, 0.7f, 0), color);
		Triangle(At(c, s, 0, 1), At(c, s, -0.7f, 0), At(c, s, 0.7f, 0), color);
	}

	void Club(Vector2 c, float s, Color color)
	{
		DrawCircleV(At(c, s, 0, -0.45f), 0.38f * s, color);
		DrawCircleV(At(c, s, -0.42f, 0.12f), 0.38f * s, color);
		DrawCircleV(At(c, s, 0.42f, 0.12f), 0.38f * s, color);
		DrawCircleV(c, 0.25f * s, color);
		Triangle(At(c, s, 0, 0.1f), At(c, s, -0.28f, 0.95f), At(c, s, 0.28f, 0.95f), color);
	}

	void Heart(Vector2 c, float s, Color color)
	{
		DrawCircleV(At(c, s, -0.32f, -0.28f), 0.37f * s, color);
		DrawCircleV(At(c, s, 0.32f, -0.28f), 0.37f * s, color);
		Triangle(At(c, s, -0.67f, -0.16f), At(c, s, 0.67f, -0.16f), At(c, s, 0.0f, 0.85f), color);
	}

	void Spade(Vector2 c, float s, Color color)
	{
		Triangle(At(c, s, 0.0f, -0.95f), At(c, s, -0.67f, 0.12f), At(c, s, 0.67f, 0.12f), color);
		DrawCircleV(At(c, s, -0.32f, 0.2f), 0.37f * s, color);
		DrawCircleV(At(c, s, 0.32f, 0.2f), 0.37f * s, color);
		Triangle(At(c, s, 0.0f, 0.2f), At(c, s, -0.26f, 0.95f), At(c, s, 0.26f, 0.95f), color);
	}

	// A suit with a dark cartoon outline.
	void Suit(int suit, Vector2 c, float s, Color color)
	{
		void (*draw)(Vector2, float, Color) = suit == 0 ? Heart : suit == 1 ? Diamond : suit == 2 ? Club : Spade;
		draw(c, s * 1.16f, INK);
		draw(c, s, color);
	}

	// ---- the room --------------------------------------------------------------------------------

	struct Stage
	{
		float width, height;
		float unit;       // 1 at a 650x400 window
		float floor_top;  // the back edge of the ring
		float back_left, back_right;
		Vector2 front_left, front_right; // front corner posts' feet (below the screen)
	};

	Stage MakeStage()
	{
		Stage stage;
		stage.width = static_cast<float>(GetScreenWidth());
		stage.height = static_cast<float>(GetScreenHeight());
		stage.unit = std::min(stage.width / 650.0f, stage.height / 400.0f);
		stage.floor_top = stage.height * 0.64f;
		stage.back_left = stage.width * 0.1f;
		stage.back_right = stage.width * 0.9f;
		stage.front_left = {-stage.width * 0.02f, stage.height * 1.1f};
		stage.front_right = {stage.width * 1.02f, stage.height * 1.1f};
		return stage;
	}

	void DrawWall(const Stage &stage, float time)
	{
		DrawRectangleGradientV(0, 0, static_cast<int>(stage.width), static_cast<int>(stage.floor_top) + 2, {84, 18, 32, 255}, {34, 8, 16, 255});

		// Damask-ish wallpaper: rows of small gold diamonds.
		const float step = 34.0f * stage.unit;
		for (int row = 0; row * step < stage.floor_top; ++row)
			for (int column = -1; column * step < stage.width + step; ++column)
			{
				const Vector2 at = {column * step + (row % 2) * step / 2.0f, row * step + step / 2.0f};
				Diamond(at, step * 0.2f, {236, 190, 88, 22});
			}

		// Two spotlights sweeping over the ring.
		for (int i = 0; i < 2; ++i)
		{
			const float side = i == 0 ? -1.0f : 1.0f;
			const Vector2 source = {stage.width / 2.0f + side * stage.width * 0.32f, -10.0f};
			const float aim = stage.width / 2.0f + std::sin(time * 0.6f + i * 2.1f) * stage.width * 0.12f;
			const float spread = stage.width * 0.17f;
			const Vector2 left = {aim - spread, stage.height * 0.86f};
			const Vector2 right = {aim + spread, stage.height * 0.86f};
			Triangle(source, left, right, {255, 240, 200, 20});
			DrawEllipse(static_cast<int>(aim), static_cast<int>(stage.height * 0.86f), spread, spread * 0.16f, {255, 240, 200, 22});
		}
	}

	// Marquee lights along the top, chasing.
	void DrawMarquee(const Stage &stage, float time)
	{
		const float band = 18.0f * stage.unit;
		DrawRectangle(0, 0, static_cast<int>(stage.width), static_cast<int>(band), {28, 8, 14, 255});
		DrawRectangle(0, static_cast<int>(band), static_cast<int>(stage.width), static_cast<int>(2.0f * stage.unit) + 1, BRASS);
		const float spacing = 20.0f * stage.unit;
		const int chase = static_cast<int>(time * 8.0f);
		for (int i = 0; i * spacing < stage.width + spacing; ++i)
		{
			const Vector2 at = {i * spacing + spacing / 2.0f, band / 2.0f};
			const bool lit = (i + chase) % 3 == 0;
			if (lit) DrawCircleV(at, 6.0f * stage.unit, {255, 220, 120, 70});
			DrawCircleV(at, 3.6f * stage.unit, lit ? Color{255, 244, 200, 255} : Color{150, 110, 60, 255});
		}
	}

	// ---- the ring ------------------------------------------------------------------------------------

	const Color ROPES[3] = {{214, 40, 56, 255}, {245, 240, 230, 255}, {40, 42, 56, 255}};

	// The heights of the three ropes above the floor at the back posts.
	float RopeHeight(const Stage &stage, int rope) { return stage.height * (0.07f + rope * 0.065f); }

	void DrawRope(const Stage &stage, Vector2 from, Vector2 to, float sag, Color color, float thickness)
	{
		const Vector2 middle = {(from.x + to.x) / 2.0f, (from.y + to.y) / 2.0f + sag};
		DrawSplineSegmentBezierQuadratic(from, middle, to, thickness + 2.5f * stage.unit, INK);
		DrawSplineSegmentBezierQuadratic(from, middle, to, thickness, color);
	}

	void DrawPost(const Stage &stage, Vector2 foot, float height, float width)
	{
		DrawRectangleRounded({foot.x - width / 2.0f - 1.5f, foot.y - height - 1.5f, width + 3.0f, height + 3.0f}, 0.4f, 6, INK);
		DrawRectangleRounded({foot.x - width / 2.0f, foot.y - height, width, height}, 0.4f, 6, BRASS);
		DrawRectangleRec({foot.x - width / 2.0f + width * 0.2f, foot.y - height, width * 0.18f, height}, {255, 236, 170, 255});
		(void)stage;
	}

	void DrawRingBack(const Stage &stage)
	{
		const float floor = stage.floor_top;
		const Vector2 back_left = {stage.back_left, floor};
		const Vector2 back_right = {stage.back_right, floor};

		// The canvas is casino felt, with a gold border and the house emblem.
		Quad(back_left, back_right, {stage.front_right.x, stage.height + 2.0f}, {stage.front_left.x, stage.height + 2.0f}, {30, 116, 72, 255});
		DrawRectangleGradientV(0, static_cast<int>(floor), static_cast<int>(stage.width), static_cast<int>(stage.height - floor), {0, 0, 0, 40}, {0, 0, 0, 0});
		const float inset = 10.0f * stage.unit;
		const Color line = {236, 206, 120, 150};
		DrawLineEx({back_left.x + inset, floor + inset * 0.6f}, {back_right.x - inset, floor + inset * 0.6f}, 2.0f * stage.unit, line);
		DrawLineEx({back_left.x + inset, floor + inset * 0.6f}, {stage.front_left.x + inset * 3.0f, stage.height}, 2.0f * stage.unit, line);
		DrawLineEx({back_right.x - inset, floor + inset * 0.6f}, {stage.front_right.x - inset * 3.0f, stage.height}, 2.0f * stage.unit, line);
		const Vector2 emblem = {stage.width / 2.0f, (floor + stage.height) / 2.0f + stage.height * 0.04f};
		DrawEllipse(static_cast<int>(emblem.x), static_cast<int>(emblem.y), stage.width * 0.14f, stage.height * 0.06f, {20, 90, 54, 255});
		DrawEllipseLines(static_cast<int>(emblem.x), static_cast<int>(emblem.y), stage.width * 0.14f, stage.height * 0.06f, line);

		// Back posts and the ropes that run along the back and down the sides.
		const float post_height = RopeHeight(stage, 2) + 14.0f * stage.unit;
		for (int rope = 0; rope < 3; ++rope)
		{
			const float h = RopeHeight(stage, rope);
			const float front_h = h * 1.6f;
			const float thickness = 3.0f * stage.unit;
			DrawRope(stage, {stage.back_left, floor - h}, {stage.back_right, floor - h}, 6.0f * stage.unit, ROPES[rope], thickness);
			DrawRope(stage, {stage.back_left, floor - h}, {stage.front_left.x, stage.front_left.y - front_h}, 8.0f * stage.unit, ROPES[rope], thickness * 1.3f);
			DrawRope(stage, {stage.back_right, floor - h}, {stage.front_right.x, stage.front_right.y - front_h}, 8.0f * stage.unit, ROPES[rope], thickness * 1.3f);
		}
		DrawPost(stage, back_left, post_height, 9.0f * stage.unit);
		DrawPost(stage, back_right, post_height, 9.0f * stage.unit);
	}

	// The front ropes, in front of the wrestlers.
	void DrawRingFront(const Stage &stage)
	{
		for (int rope = 0; rope < 3; ++rope)
		{
			const float h = RopeHeight(stage, rope) * 1.6f;
			DrawRope(stage, {stage.front_left.x, stage.front_left.y - h}, {stage.front_right.x, stage.front_right.y - h}, 12.0f * stage.unit, ROPES[rope], 4.5f * stage.unit);
		}
	}

	void DrawChipStack(Vector2 base, float unit, int count, Color color)
	{
		const float rx = 15.0f * unit;
		const float ry = 5.5f * unit;
		const float step = 4.0f * unit;
		DrawEllipse(static_cast<int>(base.x + 3.0f * unit), static_cast<int>(base.y + 2.0f * unit), rx * 1.1f, ry * 1.2f, {0, 0, 0, 70});
		for (int i = 0; i < count; ++i)
		{
			const float y = base.y - i * step;
			const float wobble = ((i * 37) % 5 - 2) * 0.6f * unit;
			DrawEllipse(static_cast<int>(base.x + wobble), static_cast<int>(y + step * 0.5f), rx, ry, INK);
			DrawRectangle(static_cast<int>(base.x + wobble - rx), static_cast<int>(y), static_cast<int>(rx * 2.0f), static_cast<int>(step * 0.5f) + 1, color);
			DrawEllipse(static_cast<int>(base.x + wobble), static_cast<int>(y), rx, ry, color);
			// White edge spots.
			for (int spot = -1; spot <= 1; ++spot)
				DrawRectangle(static_cast<int>(base.x + wobble + spot * rx * 0.62f - unit * 1.5f), static_cast<int>(y), static_cast<int>(3.0f * unit) + 1, static_cast<int>(step * 0.5f) + 1, PAPER);
			DrawEllipseLines(static_cast<int>(base.x + wobble), static_cast<int>(y), rx * 0.62f, ry * 0.62f, Alpha(PAPER, 0.7f));
		}
	}

	// ---- the wrestlers -------------------------------------------------------------------------------

	struct Wrestler
	{
		bool red;
		Vector2 feet;   // between the feet, on the canvas
		float facing;   // +1 faces right, -1 faces left
		float lean;     // degrees toward the opponent
		float squash;   // 1 = normal height
		Vector2 grip;   // where the hands lock
		bool straining; // eyes squeezed shut
		bool sweating;
	};

	Color LimbColor(const Wrestler &w) { return w.red ? CARD_RED : CARD_BLACK; }

	// A point in the wrestler's own frame (origin between the feet, +x toward the opponent,
	// h = card height) turned into screen space, following the lean.
	Vector2 Local(const Wrestler &w, float h, float x, float y)
	{
		const float angle = w.facing * w.lean * DEG2RAD;
		const float lx = x * w.facing * h;
		const float ly = y * h * w.squash;
		return {w.feet.x + lx * std::cos(angle) - ly * std::sin(angle), w.feet.y + lx * std::sin(angle) + ly * std::cos(angle)};
	}

	void Limb(Vector2 from, Vector2 to, float bend, float thickness, Color color)
	{
		// One knee or elbow, pushed out sideways from the middle.
		const Vector2 d = {to.x - from.x, to.y - from.y};
		const float length = std::max(std::sqrt(d.x * d.x + d.y * d.y), 0.001f);
		const Vector2 joint = {(from.x + to.x) / 2.0f - d.y / length * bend, (from.y + to.y) / 2.0f + d.x / length * bend};
		for (int pass = 0; pass < 2; ++pass)
		{
			const float t = pass == 0 ? thickness + 4.0f : thickness;
			const Color c = pass == 0 ? INK : color;
			DrawLineEx(from, joint, t, c);
			DrawLineEx(joint, to, t, c);
			DrawCircleV(joint, t / 2.0f, c);
			DrawCircleV(from, t / 2.0f, c);
		}
	}

	void Shoe(Vector2 at, float h, float facing, Color accent)
	{
		const Vector2 toe = {at.x + facing * h * 0.05f, at.y - h * 0.03f};
		DrawEllipse(static_cast<int>(toe.x), static_cast<int>(toe.y), h * 0.1f + 2.0f, h * 0.055f + 2.0f, INK);
		DrawEllipse(static_cast<int>(toe.x), static_cast<int>(toe.y), h * 0.1f, h * 0.055f, PAPER);
		DrawEllipse(static_cast<int>(toe.x), static_cast<int>(toe.y + h * 0.03f), h * 0.1f, h * 0.022f, accent);
	}

	void Glove(Vector2 at, float h, Color color)
	{
		DrawCircleV(at, h * 0.07f + 2.0f, INK);
		DrawCircleV(at, h * 0.07f, color);
		DrawCircleV({at.x - h * 0.02f, at.y - h * 0.02f}, h * 0.022f, {255, 255, 255, 120});
	}

	void DrawWrestler(const Wrestler &w, float h, float time)
	{
		const Color limb = LimbColor(w);
		const Color ink = w.red ? CARD_RED : CARD_BLACK;
		const float limb_width = h * 0.075f;

		DrawEllipse(static_cast<int>(w.feet.x), static_cast<int>(w.feet.y + h * 0.01f), h * 0.55f, h * 0.07f, {0, 0, 0, 80});

		// Legs: the back one braced far behind, the front one planted under the body.
		const Vector2 back_foot = {w.feet.x - w.facing * h * 0.4f, w.feet.y};
		const Vector2 front_foot = {w.feet.x + w.facing * h * 0.14f, w.feet.y};
		Limb(Local(w, h, -0.16f, -0.16f), back_foot, w.facing * h * 0.03f, limb_width, limb);
		Limb(Local(w, h, 0.12f, -0.16f), front_foot, -w.facing * h * 0.07f, limb_width, limb);
		Shoe(back_foot, h, w.facing, limb);
		Shoe(front_foot, h, w.facing, limb);

		// The far arm goes behind the body.
		const Vector2 far_hand = {w.grip.x - w.facing * h * 0.05f, w.grip.y - h * 0.07f};
		Limb(Local(w, h, 0.18f, -0.84f), far_hand, -w.facing * h * 0.06f, limb_width * 0.9f, limb);

		// The body: a playing card, leaning in.
		const float angle = w.facing * w.lean;
		rlPushMatrix();
		rlTranslatef(w.feet.x, w.feet.y, 0.0f);
		rlRotatef(angle, 0.0f, 0.0f, 1.0f);
		rlScalef(1.0f / std::sqrt(w.squash), w.squash, 1.0f);
		const float bw = h * 0.7f;
		const Rectangle body = {-bw / 2.0f, -h * 1.15f, bw, h};
		DrawRectangleRounded({body.x - 3.0f, body.y - 3.0f, body.width + 6.0f, body.height + 6.0f}, 0.16f, 10, INK);
		DrawRectangleRounded(body, 0.16f, 10, PAPER);
		DrawRectangleRoundedLinesEx({body.x + h * 0.05f, body.y + h * 0.05f, body.width - h * 0.1f, body.height - h * 0.1f}, 0.12f, 10, h * 0.018f, ink);

		// Headband with its knot flapping behind.
		const float f = w.facing;
		DrawRectangleRec({body.x, body.y + h * 0.06f, body.width, h * 0.07f}, ink);
		const float flap = std::sin(time * 14.0f + (w.red ? 0.0f : 1.0f)) * h * 0.03f;
		const Vector2 knot = {-f * bw / 2.0f, body.y + h * 0.095f};
		Triangle(knot, {knot.x - f * h * 0.2f, knot.y - h * 0.06f + flap}, {knot.x - f * h * 0.17f, knot.y + h * 0.01f + flap}, ink);
		Triangle(knot, {knot.x - f * h * 0.18f, knot.y + h * 0.05f - flap}, {knot.x - f * h * 0.12f, knot.y + h * 0.09f - flap}, ink);

		// Corner index on the side away from the opponent.
		const int suit = w.red ? 1 : 2;
		const float index_x = -f * bw * 0.34f;
		const int font = static_cast<int>(h * 0.13f);
		const char *rank = "K";
		DrawText(rank, static_cast<int>(index_x - MeasureText(rank, font) / 2.0f), static_cast<int>(body.y + h * 0.15f), font, ink);
		Suit(suit, {index_x, body.y + h * 0.33f}, h * 0.045f, ink);

		// Face, turned toward the opponent.
		const float face_x = f * bw * 0.1f;
		const float eye_y = body.y + h * 0.3f;
		for (float side : {-1.0f, 1.0f})
		{
			const Vector2 eye = {face_x + side * h * 0.09f, eye_y};
			if (w.straining)
			{
				// Squeezed shut: > <
				const float s = h * 0.045f;
				DrawLineEx({eye.x - side * s, eye.y - s}, {eye.x + side * s * 0.6f, eye.y}, h * 0.022f, INK);
				DrawLineEx({eye.x + side * s * 0.6f, eye.y}, {eye.x - side * s, eye.y + s}, h * 0.022f, INK);
			}
			else
			{
				DrawEllipse(static_cast<int>(eye.x), static_cast<int>(eye.y), h * 0.06f + 2.0f, h * 0.072f + 2.0f, INK);
				DrawEllipse(static_cast<int>(eye.x), static_cast<int>(eye.y), h * 0.06f, h * 0.072f, WHITE);
				DrawCircleV({eye.x + f * h * 0.022f, eye.y + h * 0.008f}, h * 0.032f, INK);
				DrawCircleV({eye.x + f * h * 0.012f, eye.y - h * 0.01f}, h * 0.01f, WHITE);
			}
			// Angry brows, low on the inside.
			const float inner = side < 0.0f ? 1.0f : -1.0f; // toward the nose
			DrawLineEx({eye.x - inner * h * 0.07f, eye_y - h * 0.11f}, {eye.x + inner * h * 0.05f, eye_y - h * 0.06f}, h * 0.03f, INK);
		}
		// Gritted teeth.
		const Rectangle mouth = {face_x - h * 0.1f, eye_y + h * 0.1f, h * 0.2f, h * 0.075f};
		DrawRectangleRounded({mouth.x - 2.0f, mouth.y - 2.0f, mouth.width + 4.0f, mouth.height + 4.0f}, 0.4f, 6, INK);
		DrawRectangleRounded(mouth, 0.4f, 6, WHITE);
		DrawLineEx({mouth.x, mouth.y + mouth.height / 2.0f}, {mouth.x + mouth.width, mouth.y + mouth.height / 2.0f}, 1.5f, INK);
		for (int tooth = 1; tooth < 4; ++tooth)
			DrawLineEx({mouth.x + mouth.width * tooth / 4.0f, mouth.y}, {mouth.x + mouth.width * tooth / 4.0f, mouth.y + mouth.height}, 1.5f, INK);

		// The big suit on the belly.
		Suit(suit, {0.0f, body.y + h * 0.7f}, h * 0.15f, ink);
		rlPopMatrix();

		// The near arm, in front.
		const Vector2 near_hand = {w.grip.x - w.facing * h * 0.03f, w.grip.y + h * 0.06f};
		Limb(Local(w, h, 0.2f, -0.5f), near_hand, w.facing * h * 0.12f, limb_width, limb);
		Glove(far_hand, h, limb);
		Glove(near_hand, h, limb);

		// Sweat flying off the one being pushed back.
		if (w.sweating)
		{
			for (int drop = 0; drop < 3; ++drop)
			{
				const float t = std::fmod(time * 1.4f + drop * 0.33f, 1.0f);
				const Vector2 head = Local(w, h, -0.25f, -1.12f);
				const Vector2 at = {head.x - w.facing * t * h * 0.35f, head.y - std::sin(t * PI) * h * 0.18f + t * h * 0.1f};
				const Color water = Alpha({140, 200, 255, 255}, 1.0f - t);
				DrawCircleV(at, h * 0.022f, water);
				Triangle({at.x - h * 0.02f, at.y - h * 0.008f}, {at.x + h * 0.02f, at.y - h * 0.008f}, {at.x + w.facing * h * 0.01f, at.y - h * 0.05f}, water);
			}
		}
	}

	// A comic "POW!" burst.
	void DrawImpact(Vector2 at, float size, float progress, const char *word)
	{
		const float pop = progress < 0.3f ? progress / 0.3f * 1.2f : 1.2f - (progress - 0.3f) * 0.3f;
		const float fade = progress > 0.75f ? 1.0f - (progress - 0.75f) / 0.25f : 1.0f;
		const int points = 12;
		const float outer = size * pop;
		const float inner = outer * 0.6f;
		for (int pass = 0; pass < 2; ++pass)
		{
			const float grow = pass == 0 ? 1.15f : 1.0f;
			const Color color = Alpha(pass == 0 ? Color{214, 60, 30, 255} : Color{255, 214, 70, 255}, fade);
			for (int i = 0; i < points; ++i)
			{
				const float a0 = (i / static_cast<float>(points)) * 2.0f * PI;
				const float a1 = ((i + 0.5f) / points) * 2.0f * PI;
				const float a2 = ((i + 1.0f) / points) * 2.0f * PI;
				const float spike = outer * grow * (i % 2 == 0 ? 1.0f : 0.82f);
				Triangle(at, {at.x + std::cos(a0) * inner * grow, at.y + std::sin(a0) * inner * grow}, {at.x + std::cos(a1) * spike, at.y + std::sin(a1) * spike}, color);
				Triangle(at, {at.x + std::cos(a1) * spike, at.y + std::sin(a1) * spike}, {at.x + std::cos(a2) * inner * grow, at.y + std::sin(a2) * inner * grow}, color);
			}
		}
		const int font = static_cast<int>(size * 0.55f * pop);
		const int width = MeasureText(word, font);
		DrawText(word, static_cast<int>(at.x - width / 2.0f + 2.0f), static_cast<int>(at.y - font / 2.0f + 2.0f), font, Alpha(INK, fade));
		DrawText(word, static_cast<int>(at.x - width / 2.0f), static_cast<int>(at.y - font / 2.0f), font, Alpha({200, 30, 40, 255}, fade));
	}

	// Cards and chips flung around the edges of the room, for flavour.
	void DrawProps(const Stage &stage)
	{
		const float u = stage.unit;
		DrawChipStack({stage.width * 0.05f, stage.height * 0.95f}, u * 1.3f, 7, {200, 40, 50, 255});
		DrawChipStack({stage.width * 0.11f, stage.height * 0.99f}, u * 1.3f, 4, {30, 30, 40, 255});
		DrawChipStack({stage.width * 0.94f, stage.height * 0.96f}, u * 1.3f, 6, {40, 80, 170, 255});
		DrawChipStack({stage.width * 0.88f, stage.height * 1.0f}, u * 1.3f, 3, {200, 40, 50, 255});
	}

	void DrawVignette(const Stage &stage)
	{
		const int w = static_cast<int>(stage.width);
		const int h = static_cast<int>(stage.height);
		const int edge = static_cast<int>(stage.width * 0.12f);
		DrawRectangleGradientH(0, 0, edge, h, {0, 0, 0, 110}, {0, 0, 0, 0});
		DrawRectangleGradientH(w - edge, 0, edge, h, {0, 0, 0, 0}, {0, 0, 0, 110});
	}
}

void Render::DrawCasinoScene(float time)
{
	const Stage stage = MakeStage();
	ClearBackground({34, 8, 16, 255});
	DrawWall(stage, time);
	DrawRingBack(stage);

	// The match: they shove back and forth, and every few seconds slam together.
	const float h = std::clamp(stage.height * 0.4f, 90.0f, 420.0f);
	const float shove = std::sin(time * 1.3f) * 0.7f + std::sin(time * 3.1f) * 0.3f;
	const float shove_speed = std::cos(time * 1.3f) * 0.7f * 1.3f + std::cos(time * 3.1f) * 0.3f * 3.1f;
	const float impact_period = 2.8f;
	const float impact_progress = std::fmod(time, impact_period) / 0.55f;
	const bool impact = impact_progress < 1.0f;
	const float shake = impact ? std::sin(time * 70.0f) * (1.0f - impact_progress) : 0.0f;

	const float floor_y = stage.height * 0.86f;
	const Vector2 grip = {stage.width / 2.0f + shove * stage.width * 0.045f + shake * 3.0f, floor_y - h * 0.78f};
	const float reach = h * 1.08f;

	Wrestler red;
	red.red = true;
	red.facing = 1.0f;
	red.feet = {grip.x - reach, floor_y};
	red.lean = 16.0f + shove_speed * 3.0f + shake * 4.0f;
	red.squash = 1.0f + std::sin(time * 9.0f) * 0.02f;
	red.grip = grip;
	red.straining = impact && impact_progress < 0.6f;
	red.sweating = shove_speed < -0.4f;

	Wrestler black;
	black.red = false;
	black.facing = -1.0f;
	black.feet = {grip.x + reach, floor_y};
	black.lean = 16.0f - shove_speed * 3.0f - shake * 4.0f;
	black.squash = 1.0f + std::sin(time * 9.0f + 1.7f) * 0.02f;
	black.grip = grip;
	black.straining = impact && impact_progress < 0.6f;
	black.sweating = shove_speed > 0.4f;

	DrawWrestler(red, h, time);
	DrawWrestler(black, h, time);

	if (impact)
	{
		static const char *WORDS[3] = {"POW!", "BAM!", "WHAM!"};
		const int which = static_cast<int>(time / impact_period) % 3;
		DrawImpact({grip.x, grip.y - h * 0.5f}, h * 0.3f, impact_progress, WORDS[which]);
	}

	DrawRingFront(stage);
	DrawProps(stage);
	DrawMarquee(stage, time);
	DrawVignette(stage);
}
