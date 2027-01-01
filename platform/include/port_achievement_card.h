#pragma once

#include <imgui.h>

#include <algorithm>
#include <cmath>

// The achievement notice's drawing (platform/debug_ui/achievement_toast.cpp), on ImGui alone.
namespace PortAchievementCard {

struct Card {
  const char* header = "";
  const char* title = "";
  const char* description = "";
  const char* points = ""; // empty for none
  ImTextureID badge = 0;   // 0 draws a trophy
  float done = -1.f;       // a bar this full, 0 to 1; below 0 for none
  int accent[3] = {255, 200, 80};
  float alpha = 1.f;
};

// How far in a card shown for `shown` seconds is, 0 (off screen) to 1, `age` seconds after it appeared.
inline float Slide(double age, double shown) {
  const double in = std::clamp(age / 0.35, 0.0, 1.0);
  const double out = std::clamp((shown - age) / 0.35, 0.0, 1.0);
  const double t = std::min(in, out);
  return static_cast< float >(1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t));
}

inline ImU32 Fade(int r, int g, int b, int a, float alpha) {
  return IM_COL32(r, g, b, static_cast< int >(static_cast< float >(a) * alpha));
}

// A trophy, for a badge that isn't known: not logged in, or not downloaded yet.
inline void DrawTrophy(ImDrawList* list, const ImVec2& at, float size, float alpha) {
  const auto p = [&](float x, float y) { return ImVec2(at.x + x * size, at.y + y * size); };
  const ImU32 gold = Fade(255, 200, 80, 255, alpha);
  const ImU32 dark = Fade(200, 140, 40, 255, alpha);
  list->AddRectFilled(at, p(1.f, 1.f), Fade(48, 56, 72, 255, alpha), size * 0.08f);
  list->AddCircle(p(0.27f, 0.34f), size * 0.11f, dark, 0, size * 0.05f);
  list->AddCircle(p(0.73f, 0.34f), size * 0.11f, dark, 0, size * 0.05f);
  list->PathLineTo(p(0.28f, 0.2f));
  list->PathLineTo(p(0.72f, 0.2f));
  list->PathBezierCubicCurveTo(p(0.72f, 0.46f), p(0.62f, 0.58f), p(0.5f, 0.6f));
  list->PathBezierCubicCurveTo(p(0.38f, 0.58f), p(0.28f, 0.46f), p(0.28f, 0.2f));
  list->PathFillConvex(gold);
  list->AddRectFilled(p(0.46f, 0.58f), p(0.54f, 0.72f), dark);
  list->AddRectFilled(p(0.33f, 0.71f), p(0.67f, 0.8f), gold, size * 0.03f);
}

// Where the card goes and how large it is.
struct Place {
  float x = 0.f;     // 0 left, 0.5 centre, 1 right
  bool top = false;  // else at the bottom
  float scale = 1.f; // times the overlay's text size
  float clear = 0.f; // clear of what's already this far in from its edge
};

// On the area at `origin`, `size` large. It slides in from the nearest side; centred, from above or below.
// `slide` is how far in it is. Returns how far in from its edge the next one is clear of it.
inline float Draw(ImDrawList* list, const ImVec2& origin, const ImVec2& size, const Card& card, const Place& place,
                  float slide) {
  ImFont* font = ImGui::GetFont();
  const float margin = ImGui::GetFontSize() * 1.2f;
  // The shortest card is just under 20 of its text sizes wide: smaller where that doesn't fit.
  const float text = std::min(ImGui::GetFontSize() * place.scale, (size.x - margin * 2.f) / 20.f);
  const float titleSize = text * 1.3f;
  const float smallSize = text * 0.92f;
  const float pad = text * 0.7f;
  const float gap = text * 0.25f;
  const float badge = text * 4.2f;
  const float widest = std::max(text * 4.f, std::min(text * 24.f, size.x - badge - pad * 3.f - margin * 2.f));

  const ImVec2 header = font->CalcTextSizeA(smallSize, FLT_MAX, 0.f, card.header);
  const ImVec2 points = font->CalcTextSizeA(smallSize, FLT_MAX, 0.f, card.points);
  const ImVec2 title = font->CalcTextSizeA(titleSize, FLT_MAX, widest, card.title);
  const ImVec2 description = font->CalcTextSizeA(text, FLT_MAX, widest, card.description);
  const float headerWidth = header.x + (points.x > 0.f ? points.x + pad * 1.5f : 0.f);
  const float width = std::max({headerWidth, title.x, description.x, std::min(text * 12.f, widest)});
  const bool bar = card.done >= 0.f;
  const float barHeight = text * 0.45f;
  const bool described = *card.description != 0;
  const float textHeight = header.y + gap + title.y + (described ? gap + description.y : 0.f) +
                           (bar ? gap * 2.f + barHeight : 0.f);
  const float inner = std::max(badge, textHeight);
  const ImVec2 card_(badge + width + pad * 3.f, inner + pad * 2.f);

  const float away = 1.f - slide;
  ImVec2 at(origin.x + margin + (size.x - margin * 2.f - card_.x) * place.x,
            place.top ? origin.y + std::max(margin, place.clear)
                      : origin.y + size.y - std::max(margin, place.clear) - card_.y);
  if (place.x == 0.f) {
    at.x -= away * (card_.x + margin);
  } else if (place.x == 1.f) {
    at.x += away * (card_.x + margin);
  } else {
    at.y += away * (card_.y + margin) * (place.top ? -1.f : 1.f);
  }
  const float alpha = slide * card.alpha;
  const ImVec2 end(at.x + card_.x, at.y + card_.y);
  const float round = text * 0.5f;

  list->AddRectFilled(ImVec2(at.x + 3.f, at.y + 4.f), ImVec2(end.x + 3.f, end.y + 4.f), Fade(0, 0, 0, 110, alpha), round);
  list->AddRectFilled(at, end, Fade(20, 25, 36, 240, alpha), round);
  list->AddRect(at, end, Fade(card.accent[0], card.accent[1], card.accent[2], 210, alpha), round, 0, std::max(1.5f, text * 0.1f));

  const ImVec2 image(at.x + pad, at.y + pad + (inner - badge) * 0.5f);
  if (card.badge != 0) {
    list->AddImage(card.badge, image, ImVec2(image.x + badge, image.y + badge), ImVec2(0.f, 0.f), ImVec2(1.f, 1.f),
                   Fade(255, 255, 255, 255, alpha));
  } else {
    DrawTrophy(list, image, badge, alpha);
  }

  const float x = image.x + badge + pad;
  float y = at.y + pad + (inner - textHeight) * 0.5f;
  list->AddText(font, smallSize, ImVec2(x, y), Fade(card.accent[0], card.accent[1], card.accent[2], 255, alpha), card.header);
  if (points.x > 0.f) {
    list->AddText(font, smallSize, ImVec2(end.x - pad - points.x, y), Fade(170, 180, 200, 255, alpha), card.points);
  }
  y += header.y + gap;
  list->AddText(font, titleSize, ImVec2(x, y), Fade(255, 255, 255, 255, alpha), card.title, nullptr, widest);
  y += title.y;
  if (described) {
    y += gap;
    list->AddText(font, text, ImVec2(x, y), Fade(200, 208, 222, 255, alpha), card.description, nullptr, widest);
    y += description.y;
  }
  if (bar) {
    y += gap * 2.f;
    const ImVec2 to(end.x - pad, y + barHeight);
    list->AddRectFilled(ImVec2(x, y), to, Fade(70, 78, 96, 255, alpha), barHeight * 0.5f);
    const float full = x + (to.x - x) * std::min(card.done, 1.f);
    if (full - x > barHeight) {
      list->AddRectFilled(ImVec2(x, y), ImVec2(full, to.y),
                          Fade(card.accent[0], card.accent[1], card.accent[2], 255, alpha), barHeight * 0.5f);
    }
  }
  return (place.top ? end.y - origin.y : origin.y + size.y - at.y) + text * 0.5f;
}

} // namespace PortAchievementCard
