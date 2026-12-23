#pragma once
#include "Handy2D.h"
#include <array>
#include "IO/EnumStrings.h"

//The map's sprites by tiles and slots, and how they are drawn: the camera, zoom, the selector, the ghost, the guests
struct SSpriteData
{
	SSpriteData() = default;
	SSpriteData(std::shared_ptr<CImageSprite> pSprite, int nHeight = 0, int nRotation = 0)
	{
		m_aSprites.push_back(pSprite);
		m_nHeight = nHeight;
		m_nRotation = nRotation;
	}
	SSpriteData(std::vector<std::shared_ptr<CImageSprite>> aSprites, int nHeight = 0, int nRotation = 0)
	{
		m_aSprites = aSprites;
		m_nHeight = nHeight;
		m_nRotation = nRotation;
	}
	std::vector<std::shared_ptr<CImageSprite>> m_aSprites;
	int m_nHeight; //where the image is drawn, this has the offset of the image in it too
	int m_nSortHeight = 0; //height of the thing itself in pixels: inside a slot the lower ones are drawn first
	int m_nRotation;
	std::string m_sData;
	int8_t m_nSide = -1; //it stands at this edge of the tile: if that is in front on the screen, it is drawn over the guests of the tile
	Color m_Color = { 255,255,255,255 }; //tint, white leaves the sprite as it is
};

struct STileSpriteData
{
	enum ETileSpriteSlot
	{
		Ground,
		Object,
		SmallObject0, //one for each quarter of the tile, numbered by its corner
		SmallObject1,
		SmallObject2,
		SmallObject3,
		Side0, //the edge between corners 0 and 1, and so on
		Side1,
		Side2,
		Side3,
		Cliff0,
		Cliff1,
		Cliff2,
		Cliff3,
		Support0, //the leg of the supports at corner 0, and so on
		Support1,
		Support2,
		Support3,
		SupportMiddle,
		Pipe, //the ones below the ground are only visible in the underground view, their m_sData is pipeunder
		Grid, //the outline of the ground, only in the underground view
		Guest, //the people, in the tile where their feet are
		LAST
	};
	std::array<std::vector<SSpriteData>, (int)ETileSpriteSlot::LAST> m_aSprites;
};

ENUM_STRINGS(STileSpriteData::ETileSpriteSlot,
	{ STileSpriteData::ETileSpriteSlot::Object, "object" },
	{ STileSpriteData::ETileSpriteSlot::Side0,   "fence" },
	{ STileSpriteData::ETileSpriteSlot::SmallObject0, "smallobject" },
	{ STileSpriteData::ETileSpriteSlot::Ground, "ground" }
)

//where the map is seen from
struct SMapView
{
	IntVec m_vOrigin; //where the upper left corner of tile 0,0 is in the view, at height 0
	int m_nRotation = 0;
};

//a sprite of the map that is visible at a point of the screen
struct SSpriteHit
{
	IntVec m_vTile = { -1,-1 }; //{-1,-1}: nothing there
	STileSpriteData::ETileSpriteSlot m_eSlot = STileSpriteData::Ground;
	int m_nSortHeight = 0;
	std::string m_sData;
};

//What the renderer needs to draw a guest
struct SGuestSprite
{
	float m_fX = 0, m_fY = 0; //the place in its tile, from 0 to 1
	int m_nHeight = 0; //in pixels, also the sort height
	uint8_t m_nLook = 0;
	uint32_t m_nGuest = 0; //its ID
	uint8_t m_nItem = 0; //what is in its hand: 0: nothing, or an index into m_aItemLooks + 1
	bool m_bStaff = false; //it isn't a guest, its look is in m_aStaffLooks
	bool m_bLitter = false; //trash on the ground, its look is in m_aLitterLooks. The mouse doesn't hit it
};

class CTiledMapRenderer : public CRenderLayer
{
public:

	IntVec m_vSize;
	std::vector<STileSpriteData> m_aTiles;

	CTiledMapRenderer(const IntRect& rect) : CRenderLayer(rect) {};
	void SetSize(IntVec vSize);

	void SetCamera(IntVec vPos, int nRotation);
	IntVec GetTileScreenCoord(IntVec vPos) const;
	IntVec GetTileScreenCoordPixel(IntVec vPos, int nRotation) const;
	//The map is drawn in view coordinates: the pixels of the images, before zooming. Without zoom they are the same as on the screen.
	IntVec GetTileRenderPos(IntVec vTile) const; //where the tile's 64 wide sprites go in the view, at height 0
	IntVec ScreenToView(IntVec vScreenPos) const;
	IntVec GetViewSize() const { return GetViewSize(m_nZoom); }
	//every step is double size: 1: double, 0: original, -1: half, -2: quarter. vFixedPos: this point of the screen stays where it is.
	void SetZoom(int nZoom, IntVec vFixedPos);
	int GetZoom() const { return m_nZoom; }

	//Draws the map around this rectangle into a picture, as large as it fits into vSize. It has the rotation of the main view, but not its selector.
	void RenderPreview(CRenderTarget& Target, IntVec vSize, const IntRect& Bounds);
	IntRect GetTileBounds(const std::vector<IntVec>& aTiles, int nLevel) const; //in the view, for these two
	IntRect GetGuestBounds(Vec vPos, int nHeight) const; //the same for a guest, exactly where it is. In tiles, and in pixels
	void LookAt(const std::vector<IntVec>& aTiles, int nLevel); //moves the camera, the tiles will be in the middle
	void LookAt(const IntRect& Bounds);
	int GetRotation() const { return m_nRotation; }
	void Rotate() { m_nRotation = (m_nRotation + 1) % 4; } //to the next direction

	virtual void Render() override;
	virtual void HandleEvents() override;

	//keeps the slot sorted by m_nSortHeight, at the same height the one added later is on top
	void AddSprite(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData);
	STileSpriteData& GetTileData(IntVec vPos);

	//draws the sprite in the Ground slot, over the things at the same height
	void AddSelector(IntVec vTile, SSpriteData Sprite);
	void ClearSelector();
	void ClearUnderCursor(); //before the map is replaced, these point to its old tiles
	//The ghost shows what would be built: light grey and half transparent. The mouse doesn't hit it. It can be on more tiles
	void AddGhost(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData Sprite);
	void ClearGhost();
	void ClearGhostTextures(); //they are made when a ghost needs them, and kept until this is called
	void RemoveSprites(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, const std::string& sData); //the ones with this m_sData

	//The guests are drawn in the Guest slot of their tile from these, the map fills them every frame.
	//The sprites of tile i are from m_aGuestTileStart[i] to m_aGuestTileStart[i+1]. The mouse doesn't hit them.
	std::vector<SGuestSprite> m_aGuestSprites;
	std::vector<int> m_aGuestTileStart;
	std::vector<std::shared_ptr<CImageSprite>> m_aGuestLooks; //by SGuestSprite::m_nLook, shared by all the guests
	std::vector<std::shared_ptr<CImageSprite>> m_aStaffLooks;
	std::vector<std::shared_ptr<CImageSprite>> m_aItemLooks;
	std::vector<std::shared_ptr<CImageSprite>> m_aLitterLooks;

	//The underground view: the ground is dark with a grid, what stands on it is faint, and the pipes are visible through everything.
	//The overlay is drawn over all of them, in this order. The previews don't have any of this
	bool m_bUnderground = false;
	std::vector<std::pair<IntVec, SSpriteData>> m_aOverlay;

	uint32_t GetGuestUnderCursor() const { return m_nGuestUnderCursor; } //the ID of the topmost guest at the mouse, 0: none
	IntVec GetTileUnderCursor() const { return m_vTileUnderCursor; } //the tile of the topmost sprite at the mouse, {-1,-1}: none

	const SSpriteHit& GetSurfaceUnderCursor() const { return m_SurfaceUnderCursor; } //the same, but only the ground, the roads, the water and the cliffs, whatever is standing in front of them
	const SSpriteHit& GetSpriteUnderCursor() const { return m_SpriteUnderCursor; } //the topmost sprite at the mouse, without the selector

	//Dragging with the right button moves the map. So the right click is when the button is released, if the mouse didn't move meanwhile
	bool IsRightClicked() const { return m_bRightClicked; } //in this frame, and it was pressed over the map

	void Update();
private:

	void LimitCamera(); //the middle of the view stays over the map, as if the ground was flat at height 0
	void UpdateDrag();
	void StartDrag(); //from where the mouse and the camera are now

	IntVec GetViewSize(int nZoom) const;
	std::shared_ptr<CImageSprite> MakeGhostSprite(CImageSprite& Original);
	void RenderTiles(const CRenderLayer& Layer, const SMapView& View, bool bPreview);
	void RenderUnderground(const CRenderLayer& Layer, const SMapView& View, IntVec vFrom, IntVec vTo, IntVec vStep); //the pipes and the overlay, vFrom...: the order of the tiles
	void RenderGuests(const CRenderLayer& Layer, int nTile, IntVec vTilePos, int nRotation, int nFrom, int nTo, bool bPreview); //the ones of a tile in this layer
	IntVec ViewToCamera(IntVec vPos) const; //GetTileScreenCoordPixel backwards, rounded

	IntVec m_vCameraPos;
	uint32_t m_nGuestUnderCursor = 0;
	size_t m_nSpritesBelowGuest = 0; //how many of m_aSpritesUnderCursor were drawn before that guest
	int m_nRotation = 0;
	int m_nZoom = 0;
	CRenderTarget m_ZoomTarget; //the zoomed map is drawn in its original size first, so the tiles always fit together

	IntVec m_vTileSize = { 32,16 };
	IntVec m_vTileSizePixel = { 2,1 };
	int nTilePixels = 16;
	bool m_bRightHeld = false; //it was pressed over the map
	bool m_bDragged = false; //and the mouse moved since then
	bool m_bRightClicked = false;
	IntVec m_vDragMouse, m_vDragCamera; //where they were at the start
	int m_nDragRotation = 0;
	float m_fEdgeTime = 0; //how long the mouse is at the edge of the window
	static Vec GetPlaceOnTile(float fX, float fY, int nRotation); //from the tile's corner in the view, at height 0

	struct SSpriteBinding
	{
		SSpriteHit m_Hit;
		IntVec m_vClickCoord;
		std::weak_ptr<CImageSprite> m_pSprite;
	};
	std::vector<SSpriteBinding> m_aSpritesUnderCursor;
	std::vector<IntVec> m_aSelectorTiles; //the tiles that have selector sprites
	std::vector<IntVec> m_aGhostTiles; //the tiles with ghosts on them
	std::map<size_t, std::string> m_mGhostTextures; //the names of the grey copies, by the hash of the original
	IntVec m_vTileUnderCursor = { -1,-1 };
	SSpriteHit m_SpriteUnderCursor;
	SSpriteHit m_SurfaceUnderCursor;
};
