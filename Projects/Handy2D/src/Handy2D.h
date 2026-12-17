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
#include "Macros.h"
#include "Geometry.h"
#include "Color.h"
#include "GameTime.h"
#include "Keys.h"
#include "Input.h"

//core: window, main loop, game logic
#include "GameLogic.h"
#include "sdlmanager.h"

//rendering
#include "Texture.h"
#include "Font.h"
#include "PaintedImage.h"
#include "Sprite.h"
#include "TextboxSprite.h"
#include "RenderLayer.h"
#include "C64Renderer.h"
#include "GuiLayer.h"

//game objects
#include "GameObject.h"
#include "CollisionManager.h"

//audio
#include "Audio.h"
#include "Sound.h"
