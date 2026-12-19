#pragma once
//Umbrella header for the Handy2D engine: game code can include only this.
//(It is also the natural precompiled header, if one is ever wanted.)

//standard library used throughout the engine's interface
#include <cmath>
#include <cstdio>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

//basics
#include "Core/Macros.h"
#include "Core/Geometry.h"
#include "Core/Color.h"
#include "Core/GameTime.h"
#include "Core/Keys.h"
#include "Core/Input.h"

//core: window, main loop, game logic
#include "Core/GameLogic.h"
#include "Core/sdlmanager.h"

//rendering
#include "Render/Texture.h"
#include "Render/Font.h"
#include "Render/PaintedImage.h"
#include "Render/Sprite.h"
#include "Render/TextboxSprite.h"
#include "Render/RenderLayer.h"
#include "Render/RenderTarget.h"
#include "Render/C64Renderer.h"
#include "Render/GuiLayer.h"
#include "Render/GuiControls.h"

//game objects
#include "Game/GameObject.h"
#include "Game/CollisionManager.h"

//audio
#include "Audio/Audio.h"
#include "Audio/Sound.h"
