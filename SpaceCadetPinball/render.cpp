#include "pch.h"
#include "render.h"

#include "fullscrn.h"
#include "GroupData.h"
#include "options.h"
#include "pb.h"
#include "score.h"
#include "TPinballTable.h"
#include "TBall.h"
#include "TFlipper.h"
#include "TFlagSpinner.h"
#include "winmain.h"
#include "DebugOverlay.h"
#include "proj.h"
#include "HdRenderer.h"

std::vector<render_sprite*> render::sprite_list, render::ball_list;
zmap_header_type* render::background_zmap;
int render::zmap_offsetX, render::zmap_offsetY, render::offset_x, render::offset_y;
rectangle_type render::vscreen_rect;
gdrv_bitmap8 *render::vscreen, *render::background_bitmap, *render::ball_bitmap[20];
zmap_header_type* render::zscreen;
SDL_Rect render::DestinationRect{}, render::GuideRect{};
bool render::EnhancedGraphics = true;
int render::HdAssetCount{};
std::vector<EmissiveRegion> render::EmissiveRegions;

render_sprite::render_sprite(VisualTypes visualType, gdrv_bitmap8* bmp, zmap_header_type* zMap,
	int xPosition, int yPosition, rectangle_type* boundingRect)
{
	Bmp = bmp;
	ZMap = zMap;
	VisualType = visualType;
	DeleteFlag = false;
	OccludedSprites = nullptr;
	DirtyRect = rectangle_type{};
	DirtyFlag = visualType != VisualTypes::Ball;
	ZMapOffestX = 0;
	ZMapOffestY = 0;
	Depth = 0xffFF;

	if (boundingRect)
	{
		BoundingRect = *boundingRect;
	}
	else
	{
		BoundingRect.Width = -1;
		BoundingRect.Height = -1;
		BoundingRect.XPosition = 0;
		BoundingRect.YPosition = 0;
	}

	BmpRect.XPosition = xPosition;
	BmpRect.YPosition = yPosition;
	if (bmp)
	{
		BmpRect.Width = bmp->Width;
		BmpRect.Height = bmp->Height;
	}
	else
	{
		BmpRect.Width = 0;
		BmpRect.Height = 0;
	}
	DirtyRectPrev = BmpRect;

	if (!ZMap && VisualType != VisualTypes::Ball)
	{
		assertm(false, "Background zMap should not be used");
		ZMap = render::background_zmap;
		ZMapOffestY = xPosition - render::zmap_offsetX;
		ZMapOffestX = yPosition - render::zmap_offsetY;
	}

	render::AddSprite(*this);
}

render_sprite::~render_sprite()
{
	render::RemoveSprite(*this);
	delete OccludedSprites;
}

void render_sprite::set(gdrv_bitmap8* bmp, zmap_header_type* zMap, int xPos, int yPos)
{
	if (Bmp == bmp && ZMap == zMap && BmpRect.XPosition == xPos && BmpRect.YPosition == yPos)
		return;

	Bmp = bmp;
	ZMap = zMap;
	DirtyFlag = VisualType != VisualTypes::Ball;
	BmpRect.XPosition = xPos;
	BmpRect.YPosition = yPos;
	if (bmp) 
	{
		BmpRect.Width = bmp->Width;
		BmpRect.Height = bmp->Height;
	}
}

void render_sprite::ball_set(gdrv_bitmap8* bmp, float depth, int xPos, int yPos)
{
	set(bmp, ZMap,xPos, yPos);
	Depth = proj::NormalizeDepth(depth);
}

void render::init(gdrv_bitmap8* bmp, int width, int height)
{
	vscreen = new gdrv_bitmap8(width, height, false);
	zscreen = new zmap_header_type(width, height, width);
	zdrv::fill(zscreen, zscreen->Width, zscreen->Height, 0, 0, 0xFFFF);
	vscreen_rect.YPosition = 0;
	vscreen_rect.XPosition = 0;
	vscreen_rect.Width = width;
	vscreen_rect.Height = height;
	vscreen->YPosition = 0;
	vscreen->XPosition = 0;
	for (auto& ballBmp : ball_bitmap)
		ballBmp = new gdrv_bitmap8(64, 64, false);

	background_bitmap = bmp;
	HdRenderer::Init(vscreen);
	if (bmp)
		gdrv::copy_bitmap(vscreen, width, height, 0, 0, bmp, 0, 0);
	else
		gdrv::fill_bitmap(vscreen, vscreen->Width, vscreen->Height, 0, 0, 0);

	recreate_screen_texture();
}

void render::uninit()
{
	HdRenderer::Shutdown();
	delete vscreen;
	delete zscreen;

	// Sprite destructor removes it from the list.
	while (!sprite_list.empty())
		delete sprite_list[0];
	while (!ball_list.empty())
		delete ball_list[0];
	for (auto& ballBmp : ball_bitmap)
		delete ballBmp;
	DebugOverlay::UnInit();
}

void render::recreate_screen_texture()
{
	vscreen->CreateTexture(options::Options.LinearFiltering ? "linear" : "nearest", SDL_TEXTUREACCESS_STREAMING);
}

void render::Interpolate(float alpha)
{
	if (!pb::MainTable) return;
	alpha = Clamp(alpha, 0.f, 1.f);
	for (auto ball : pb::MainTable->BallList)
		if (ball->ActiveFlag && ball->RenderSprite->Bmp)
			ball->DrawPose(ball->Sample(alpha));
	for (auto bat : pb::MainTable->FlipperList)
		bat->DrawSample(alpha);
	update(true);
}

void render::update(bool presentationOnly)
{
	unpaint_balls();
	if (!presentationOnly) HdRenderer::AnimateDischarges(sprite_list);

	// Clip dirty sprites with vScreen, clear clipping (dirty) rectangles
	for (const auto sprite : sprite_list)
	{
		if (!presentationOnly && sprite->Spinner) sprite->Spinner->RefreshVisualPhase();
		if (!presentationOnly && sprite->HdPlunger) HdRenderer::UpdatePlunger(*sprite);
		if (!sprite->DirtyFlag)
			continue;

		bool clearSprite = false;
		switch (sprite->VisualType)
		{
		case VisualTypes::Sprite:
			if (sprite->Spinner || sprite->HdPlunger || sprite->HasHdMount())
				sprite->DirtyRect = sprite->BoundingRect;
			else if (sprite->DirtyRectPrev.Width > 0)
				maths::enclosing_box(sprite->DirtyRectPrev, sprite->BmpRect, sprite->DirtyRect);

			if (maths::rectangle_clip(sprite->DirtyRect, vscreen_rect, &sprite->DirtyRect))
				clearSprite = true;
			else
				sprite->DirtyRect.Width = -1;
			break;
		case VisualTypes::Background:
			if (maths::rectangle_clip(sprite->BmpRect, vscreen_rect, &sprite->DirtyRect))
				clearSprite = !sprite->Bmp;
			else
				sprite->DirtyRect.Width = -1;
			break;
		default: break;
		}

		if (clearSprite)
		{
			auto yPos = sprite->DirtyRect.YPosition;
			auto width = sprite->DirtyRect.Width;
			auto xPos = sprite->DirtyRect.XPosition;
			auto height = sprite->DirtyRect.Height;
			zdrv::fill(zscreen, width, height, xPos, yPos, 0xFFFF);
			HdRenderer::ClearDepth(width, height, xPos, yPos);
			if (background_bitmap)
				gdrv::copy_bitmap(vscreen, width, height, xPos, yPos, background_bitmap, xPos, yPos);
			else
				gdrv::fill_bitmap(vscreen, width, height, xPos, yPos, 0);
		}
	}

	// Paint dirty rectangles of dirty sprites
	for (auto sprite : sprite_list)
	{
		if (!sprite->DirtyFlag)
			continue;

		repaint(*sprite);
		sprite->DirtyFlag = false;
		sprite->DirtyRectPrev = sprite->DirtyRect;
		if (sprite->DeleteFlag)
			delete sprite;
	}

	paint_balls();
}

void render::AddSprite(render_sprite& sprite)
{
	auto& list = sprite.VisualType == VisualTypes::Ball ? ball_list : sprite_list;
	list.push_back(&sprite);
}

void render::RemoveSprite(render_sprite& sprite)
{
	auto& list = sprite.VisualType == VisualTypes::Ball ? ball_list : sprite_list;
	auto it = std::find(list.begin(), list.end(), &sprite);
	if (it != list.end())
		list.erase(it);
}

void render::set_background_zmap(zmap_header_type* zMap, int offsetX, int offsetY)
{
	background_zmap = zMap;
	zmap_offsetX = offsetX;
	zmap_offsetY = offsetY;
}

void render::repaint(const render_sprite& sprite)
{
	rectangle_type clipRect{};
	if (!sprite.OccludedSprites || sprite.VisualType == VisualTypes::Ball || sprite.DirtyRect.Width <= 0)
		return;

	for (auto refSprite : *sprite.OccludedSprites)
	{
		if (!refSprite->DeleteFlag && refSprite->Bmp)
		{
			if (refSprite->Spinner) refSprite->Spinner->PaintHd(sprite.DirtyRect);
			if (refSprite->HdPlunger) HdRenderer::PaintPlunger(*refSprite, sprite.DirtyRect);
			if (refSprite->HasHdMount()) HdRenderer::PaintMountedLamp(*refSprite, sprite.DirtyRect);
			if (maths::rectangle_clip(refSprite->BmpRect, sprite.DirtyRect, &clipRect))
				zdrv::paint(
					clipRect.Width,
					clipRect.Height,
					vscreen,
					clipRect.XPosition,
					clipRect.YPosition,
					zscreen,
					clipRect.XPosition,
					clipRect.YPosition,
					refSprite->Bmp,
					clipRect.XPosition - refSprite->BmpRect.XPosition,
					clipRect.YPosition - refSprite->BmpRect.YPosition,
					refSprite->ZMap,
					clipRect.XPosition + refSprite->ZMapOffestY - refSprite->BmpRect.XPosition,
					clipRect.YPosition + refSprite->ZMapOffestX - refSprite->BmpRect.YPosition,
					!refSprite->Spinner && !refSprite->HdPlunger && !refSprite->HasHdMount());
		}
	}
}


void render::paint_balls()
{
	// Sort ball sprites by ascending depth
	std::sort(ball_list.begin(), ball_list.end(), [](const render_sprite* lhs, const render_sprite* rhs)
	{
		return lhs->Depth < rhs->Depth;
	});

	// For balls that clip vScreen: save original vScreen contents and paint ball bitmap.
	for (auto index = 0u; index < ball_list.size(); ++index)
	{
		auto ball = ball_list[index];
		auto dirty = &ball->DirtyRect;
		if (ball->Bmp && maths::rectangle_clip(ball->BmpRect, vscreen_rect, &ball->DirtyRect))
		{
			int xPos = dirty->XPosition;
			int yPos = dirty->YPosition;
			gdrv::copy_bitmap(ball_bitmap[index], dirty->Width, dirty->Height, 0, 0, vscreen, xPos, yPos);
			zdrv::paint_flat(
				dirty->Width,
				dirty->Height,
				vscreen,
				xPos,
				yPos,
				zscreen,
				xPos,
				yPos,
				ball->Bmp,
				xPos - ball->BmpRect.XPosition,
				yPos - ball->BmpRect.YPosition,
				ball->Depth);
		}
		else
		{
			dirty->Width = -1;
		}
	}
}

void render::unpaint_balls()
{
	// Restore portions of vScreen saved during previous paint_balls call.
	for (int index = static_cast<int>(ball_list.size()) - 1; index >= 0; index--)
	{
		auto curBall = ball_list[index];
		if (curBall->DirtyRect.Width > 0)
			gdrv::copy_bitmap(
				vscreen,
				curBall->DirtyRect.Width,
				curBall->DirtyRect.Height,
				curBall->DirtyRect.XPosition,
				curBall->DirtyRect.YPosition,
				ball_bitmap[index],
				0,
				0);

		curBall->DirtyRectPrev = curBall->DirtyRect;
	}
}

void render::shift(int offsetX, int offsetY)
{
	offset_x += offsetX;
	offset_y += offsetY;
}

void render::build_occlude_list()
{
	std::vector<render_sprite*>* spriteArr = nullptr;
	for (auto mainSprite : sprite_list)
	{
		if (mainSprite->OccludedSprites)
		{
			delete mainSprite->OccludedSprites;
			mainSprite->OccludedSprites = nullptr;
		}

		if (!mainSprite->DeleteFlag && mainSprite->BoundingRect.Width != -1)
		{
			if (!spriteArr)
				spriteArr = new std::vector<render_sprite*>();

			for (auto refSprite : sprite_list)
			{
				if (!refSprite->DeleteFlag
					&& refSprite->BoundingRect.Width != -1
					&& maths::rectangle_clip(mainSprite->BoundingRect, refSprite->BoundingRect, nullptr))
				{
					spriteArr->push_back(refSprite);
				}
			}

			if (mainSprite->Bmp && spriteArr->size() < 2)
				spriteArr->clear();
			if (!spriteArr->empty())
			{
				mainSprite->OccludedSprites = spriteArr;
				spriteArr = nullptr;
			}
		}
	}

	delete spriteArr;
}

void render::SpriteViewer(bool* show)
{
	static const char* BitmapTypes[] =
	{
		"None",
		"RawBitmap",
		"DibBitmap",
		"Spliced",
	};
	static float scale = 1.0f;
	auto uv_min = ImVec2(0.0f, 0.0f); // Top-left
	auto uv_max = ImVec2(1.0f, 1.0f); // Lower-right
	auto tint_col = ImVec4(1.0f, 1.0f, 1.0f, 1.0f); // No tint
	auto border_col = ImVec4(1.0f, 1.0f, 1.0f, 0.5f); // 50% opaque white

	if (ImGui::Begin("Sprite viewer", show, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_MenuBar))
	{
		if (ImGui::BeginMenuBar())
		{
			ImGui::SliderFloat("Sprite scale", &scale, 0.1f, 10.0f, "scale = %.3f");
			ImGui::EndMenuBar();
		}

		for (const auto group : pb::record_table->Groups)
		{
			bool emptyGroup = true;
			for (int i = 0; i <= 2; i++)
			{
				auto bmp = group->GetBitmap(i);
				if (bmp)
				{
					emptyGroup = false;
					break;
				}
			}
			if (emptyGroup)
				continue;

			ImGui::Text("Group: %d, name:%s", group->GroupId, group->GroupName.c_str());
			for (int i = 0; i <= 2; i++)
			{
				auto bmp = group->GetBitmap(i);
				if (!bmp)
					continue;

				auto type = BitmapTypes[static_cast<uint8_t>(bmp->BitmapType)];
				ImGui::Text("type:%s, size:%d, resolution: %dx%d, offset:%dx%d", type,
				            bmp->Resolution,
				            bmp->Width, bmp->Height, bmp->XPosition, bmp->YPosition);
			}

			for (int same = 0, i = 0; i <= 2; i++)
			{
				auto bmp = group->GetBitmap(i);
				if (!bmp)
					continue;

				gdrv::CreatePreview(*bmp);
				if (bmp->Texture)
				{
					if (!same)
						same = true;
					else
						ImGui::SameLine();

					ImGui::Image(bmp->Texture, ImVec2(bmp->Width * scale, bmp->Height * scale),
					             uv_min, uv_max, tint_col, border_col);
				}
			}

			for (int same = 0, i = 0; i <= 2; i++)
			{
				auto zMap = group->GetZMap(i);
				if (!zMap)
					continue;

				zdrv::CreatePreview(*zMap);
				if (zMap->Texture)
				{
					if (!same)
						same = true;
					else
						ImGui::SameLine();
					ImGui::Image(zMap->Texture, ImVec2(zMap->Width * scale, zMap->Height * scale),
					             uv_min, uv_max, tint_col, border_col);
				}
			}
		}
	}
	ImGui::End();
}

bool render::GetVisibleBallImage(const TBall& ball, SDL_FRect& image, SDL_FRect& fieldClip)
{
	const auto sprite = ball.RenderSprite;
	if (!ball.ActiveFlag || !sprite || !sprite->Bmp || sprite->DirtyRect.Width <= 0 || !vscreen || !pb::MainTable)
		return false;

	float cx, cy, rx, ry;
	if (EnhancedGraphics && HdAssetCount)
	{
		// The HD sphere pass has already tested every sample against the raised hardware.
		if (!sprite->HdBallVisible) return false;
		const auto center = proj::BallImage(ball.VisualPosition, ball.Radius, rx);
		rx *= HdRenderer::BallScale();
		cx = center.X;
		cy = center.Y;
		ry = rx;
	}
	else
	{
		const auto& dirty = sprite->DirtyRect;
		const auto& box = sprite->BmpRect;
		const int right = std::min(dirty.XPosition + dirty.Width, pb::MainTable->Width);
		bool visible = false;
		for (int y = dirty.YPosition; !visible && y < dirty.YPosition + dirty.Height; ++y)
			for (int x = dirty.XPosition; x < right; ++x)
			{
				const auto pixel = (y-box.YPosition) * sprite->Bmp->Stride + x-box.XPosition;
				if (sprite->Bmp->BmpBufPtr1[pixel].Color && zscreen->ZPtr1[y*zscreen->Stride+x] > sprite->Depth)
				{
					visible = true;
					break;
				}
			}
		if (!visible) return false;
		rx = box.Width * .5f;
		ry = box.Height * .5f;
		cx = box.XPosition + rx;
		cy = box.YPosition + ry;
	}
	const float sx = float(DestinationRect.w) / vscreen->Width, sy = float(DestinationRect.h) / vscreen->Height;
	const float x = DestinationRect.x + offset_x * fullscrn::ScaleX;
	const float y = DestinationRect.y + offset_y * fullscrn::ScaleY;
	image = {x + (cx-rx)*sx, y + (cy-ry)*sy, rx*2*sx, ry*2*sy};
	const float left = std::max(float(DestinationRect.x), x), top = std::max(float(DestinationRect.y), y);
	const float right = std::min(float(DestinationRect.x), x) + pb::MainTable->Width*sx;
	const float bottom = std::min(float(DestinationRect.y), y) + DestinationRect.h;
	fieldClip = {left, top, right-left, bottom-top};
	return image.w > 0 && image.h > 0 && fieldClip.w > 0 && fieldClip.h > 0;
}

void render::PresentVScreen(float decorTime)
{
	const auto& target=GuideRect.w?GuideRect:DestinationRect;
	const int dx=GuideRect.w?0:offset_x, dy=GuideRect.w?0:offset_y;
	EmissiveRegions.clear();
	SDL_Texture* texture = EnhancedGraphics ? HdRenderer::Frame() : nullptr;
	const int scale = texture ? HdRenderer::Scale : 1;
	if (!texture)
	{
		vscreen->BlitToTexture();
		texture = vscreen->Texture;
	}

	if (dx == 0 && dy == 0)
	{
		SDL_RenderCopy(winmain::Renderer, texture, nullptr, &target);
	}
	else
	{
		auto tableWidthCoef = static_cast<float>(pb::MainTable->Width) / vscreen->Width;
		auto srcSeparationX = static_cast<int>(round(vscreen->Width * tableWidthCoef));
		auto srcBoardRect = SDL_Rect
		{
			0, 0,
			srcSeparationX * scale, vscreen->Height * scale
		};
		auto srcSidebarRect = SDL_Rect
		{
			srcSeparationX * scale, 0,
			(vscreen->Width - srcSeparationX) * scale, vscreen->Height * scale
		};

#if SDL_VERSION_ATLEAST(2, 0, 10)
		// SDL_RenderCopyF was added in 2.0.10
		auto dstSeparationX = target.w * tableWidthCoef;
		auto dstBoardRect = SDL_FRect
		{
			target.x + dx * fullscrn::ScaleX,
			target.y + dy * fullscrn::ScaleY,
			dstSeparationX, static_cast<float>(target.h)
		};
		auto dstSidebarRect = SDL_FRect
		{
			target.x + dstSeparationX, static_cast<float>(target.y),
			target.w - dstSeparationX, static_cast<float>(target.h)
		};

		SDL_RenderCopyF(winmain::Renderer, texture, &srcBoardRect, &dstBoardRect);
		SDL_RenderCopyF(winmain::Renderer, texture, &srcSidebarRect, &dstSidebarRect);
#else
		// SDL_RenderCopy cannot express sub pixel offset.
		// Vscreen shift is required for that.
		auto dstSeparationX = static_cast<int>(target.w * tableWidthCoef);
		auto scaledOffX = static_cast<int>(round(dx * fullscrn::ScaleX));
		if (dx != 0 && scaledOffX == 0)
			scaledOffX = Sign(dx);
		auto scaledOffY = static_cast<int>(round(dy * fullscrn::ScaleY));
		if (dy != 0 && scaledOffX == 0)
			scaledOffY = Sign(dy);

		auto dstBoardRect = SDL_Rect
		{
			target.x + scaledOffX, target.y + scaledOffY,
			dstSeparationX, target.h
		};
		auto dstSidebarRect = SDL_Rect
		{
			target.x + dstSeparationX, target.y,
			target.w - dstSeparationX, target.h
		};

		SDL_RenderCopy(winmain::Renderer, texture, &srcBoardRect, &dstBoardRect);
		SDL_RenderCopy(winmain::Renderer, texture, &srcSidebarRect, &dstSidebarRect);
#endif
	}

	if (scale > 1 && pb::MainTable)
	{
		const SDL_FRect dest{
			target.x + dx * fullscrn::ScaleX, target.y + dy * fullscrn::ScaleY,
			static_cast<float>(target.w), static_cast<float>(target.h)};
		HdRenderer::Effects(sprite_list, ball_list, *zscreen, pb::MainTable->Width, dest, decorTime);
	}
	if (options::Options.DebugOverlay)
	{
		DebugOverlay::DrawOverlay();
	}
}
