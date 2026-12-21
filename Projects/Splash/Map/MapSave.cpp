#include "TiledMapRenderer.h"
#include <fstream>
#include <iterator>
#include <direct.h>
#define NOMINMAX
#include <Windows.h>
#include "IO/IOKinds.h"
#include "Assets/Asset.h"
#include "Assets/EdgeAsset.h"
#include "Assets/PoolAsset.h"

//Saving and loading the map. The file is json, written through the schemas of the structs below.
//The grid of the tiles is stored by field, one row of the map in each line, everything else is a list of the things on the map.
//The assets are stored by their names, the things on the map refer to the lists of the used types by index, like in the map itself.

ENUM_STRINGS(EPoolState,
	{ EPoolState::Empty,    "empty" },
	{ EPoolState::Filling,  "filling" },
	{ EPoolState::Filled,   "filled" },
	{ EPoolState::Draining, "draining" }
)

namespace
{
	//the version of the format. A file of a newer one isn't loaded, older ones can be converted when the format changes
	const int g_nSaveVersion = 1;

	struct SSavedObject
	{
		int m_nX = 0, m_nY = 0;
		std::string m_sAsset;
		int m_nHeight = 0; //in pixels
		int m_nCorner = 0;
		int m_nRotation = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_sAsset, "asset");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nCorner, "corner");
			IO_MEMBER(m_nRotation, "rotation");
		}
	};

	struct SSavedEdge
	{
		int m_nX = 0, m_nY = 0;
		std::string m_sAsset;
		int m_nHeight = 0;
		int m_nSlope = 0;
		int m_nEdge = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_sAsset, "asset");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nSlope, "slope");
			IO_MEMBER(m_nEdge, "edge");
		}
	};

	struct SSavedRoad
	{
		int m_nX = 0, m_nY = 0;
		int m_nHeight = 0;
		int m_nSlope = -1;
		int m_nRoadType = 0;
		int m_nSupportType = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nSlope, "slope");
			IO_MEMBER(m_nRoadType, "type");
			IO_MEMBER(m_nSupportType, "support");
		}
	};

	struct SSavedPoolTile
	{
		int m_nX = 0, m_nY = 0;
		int m_nHeight = 0;
		int m_nPoolID = 0;
		int m_nDepth = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nPoolID, "pool");
			IO_MEMBER(m_nDepth, "depth");
		}
	};

	struct SSavedPool
	{
		int m_nID = 0;
		int m_nPoolType = 0;
		std::string m_sName;
		EPoolState m_eState = EPoolState::Empty;
		double m_fWater = 0;
		double m_fDirt = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nID, "id");
			IO_MEMBER(m_nPoolType, "type");
			IO_MEMBER(m_sName, "name");
			IO_MEMBER(m_eState, "state");
			IO_MEMBER(m_fWater, "water");
			IO_MEMBER(m_fDirt, "dirt");
		}
	};

	struct SMapSave
	{
		int m_nVersion = 0;
		int m_nWidth = 0, m_nHeight = 0;

		//the types used on the map, by name
		std::vector<std::string> m_aTileTypes;
		std::vector<std::string> m_aRoadTypes;
		std::vector<std::string> m_aSupportTypes;
		std::vector<std::string> m_aPoolTypes;
		std::string m_sCliffType;

		//one row of the map in each: the four corners of every tile, the ground type, the level of the water
		std::vector<std::vector<int>> m_aHeights;
		std::vector<std::vector<int>> m_aGround;
		std::vector<std::vector<int>> m_aWater;

		std::vector<SSavedObject> m_aObjects;
		std::vector<SSavedEdge> m_aEdges;
		std::vector<SSavedRoad> m_aRoads;
		std::vector<SSavedPoolTile> m_aPoolTiles;
		std::vector<SSavedPool> m_aPools;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nVersion, "version");
			IO_MEMBER(m_nWidth, "width");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_aTileTypes, "groundtypes");
			IO_MEMBER(m_aRoadTypes, "roadtypes");
			IO_MEMBER(m_aSupportTypes, "supporttypes");
			IO_MEMBER(m_aPoolTypes, "pooltypes");
			IO_MEMBER(m_sCliffType, "cliff");
			IO_MEMBER(m_aHeights, "heights");
			IO_MEMBER(m_aGround, "ground");
			IO_MEMBER(m_aWater, "water");
			IO_MEMBER(m_aObjects, "objects");
			IO_MEMBER(m_aEdges, "railings");
			IO_MEMBER(m_aRoads, "roads");
			IO_MEMBER(m_aPoolTiles, "pooltiles");
			IO_MEMBER(m_aPools, "pools");
		}
	};

	const CIOSchema& GetSaveSchema()
	{
		static const CIOSchema Schema = CIOSchema::Create<SMapSave>();
		return Schema;
	}

	//the name of an object of the data store, empty if it isn't there
	template <class T>
	std::string FindName(const T* pObject)
	{
		for (const auto& Item : CDataStore::GetInstance().GetAll<T>())
		{
			if (&Item.second == pObject) return Item.first;
		}
		return std::string();
	}

	template <class T>
	std::vector<std::string> GetNames(const std::vector<TDataLink<T>>& aLinks)
	{
		std::vector<std::string> aNames;
		for (const TDataLink<T>& Link : aLinks) aNames.push_back(Link.GetName());
		return aNames;
	}

	template <class T>
	std::vector<TDataLink<T>> MakeLinks(const std::vector<std::string>& aNames)
	{
		std::vector<TDataLink<T>> aLinks;
		for (const std::string& sName : aNames) aLinks.push_back(TDataLink<T>(sName));
		return aLinks;
	}

	//The paths are UTF-8, Windows needs them as UTF-16 to find folders with any name
	std::wstring ToWide(const std::string& sText)
	{
		const int nLength = MultiByteToWideChar(CP_UTF8, 0, sText.c_str(), -1, nullptr, 0);
		if (nLength <= 0) return std::wstring();
		std::wstring sResult(nLength, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, sText.c_str(), -1, &sResult[0], nLength);
		sResult.resize(nLength - 1);
		return sResult;
	}

	//all the folders of the path, the ones that are there already are left as they are
	void MakeFolders(const std::wstring& sPath)
	{
		for (size_t i = sPath.find_first_of(L"/\\"); i != std::wstring::npos; i = sPath.find_first_of(L"/\\", i + 1))
		{
			if (i > 0) _wmkdir(sPath.substr(0, i).c_str());
		}
	}

	//Like json11's dump, but the lists of the top level are written one item in a line, so the file can be read and compared
	std::string DumpSave(const json11::Json& jSave)
	{
		std::string sResult = "{\n";
		bool bFirst = true;
		for (const auto& Item : jSave.object_items())
		{
			if (!bFirst) sResult += ",\n";
			bFirst = false;
			sResult += "\t" + json11::Json(Item.first).dump() + ": ";

			const json11::Json::array& aItems = Item.second.array_items();
			const bool bList = Item.second.is_array() && !aItems.empty() && (aItems[0].is_array() || aItems[0].is_object());
			if (!bList)
			{
				sResult += Item.second.dump();
				continue;
			}
			sResult += "[\n";
			for (size_t i = 0; i < aItems.size(); ++i)
			{
				sResult += "\t\t" + aItems[i].dump() + (i + 1 < aItems.size() ? ",\n" : "\n");
			}
			sResult += "\t]";
		}
		return sResult + "\n}\n";
	}
}

bool CTiledMap::SaveToFile(const std::string& sPath, std::string& sError) const
{
	SMapSave Save;
	Save.m_nVersion = g_nSaveVersion;
	Save.m_nWidth = m_vSize.x;
	Save.m_nHeight = m_vSize.y;
	Save.m_aTileTypes = GetNames(m_aTileTypes);
	Save.m_aRoadTypes = GetNames(m_aRoadTypes);
	Save.m_aSupportTypes = GetNames(m_aSupportTypes);
	Save.m_aPoolTypes = GetNames(m_aPoolTypes);
	Save.m_sCliffType = m_CliffType.GetName();

	for (int y = 0; y < m_vSize.y; ++y)
	{
		std::vector<int> aHeights, aGround, aWater;
		for (int x = 0; x < m_vSize.x; ++x)
		{
			const STileData& Tile = m_aTiles[y * m_vSize.x + x];
			aHeights.insert(aHeights.end(), Tile.m_aHeights, Tile.m_aHeights + 4);
			aGround.push_back(Tile.m_nTileType);
			aWater.push_back(Tile.m_nWaterHeight);
		}
		Save.m_aHeights.push_back(aHeights);
		Save.m_aGround.push_back(aGround);
		Save.m_aWater.push_back(aWater);
	}

	for (int y = 0; y < m_vSize.y; ++y)
	{
		for (int x = 0; x < m_vSize.x; ++x)
		{
			const int nIndex = y * m_vSize.x + x;
			for (const SPlacedObject& Object : m_aObjects[nIndex])
			{
				SSavedObject Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_sAsset = FindName(Object.m_pAsset);
				Saved.m_nHeight = Object.m_nHeight;
				Saved.m_nCorner = Object.m_nCorner;
				Saved.m_nRotation = Object.m_nRotation;
				Save.m_aObjects.push_back(Saved);
			}
			for (const SPlacedEdge& Edge : m_aEdges[nIndex])
			{
				SSavedEdge Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_sAsset = FindName(Edge.m_pAsset);
				Saved.m_nHeight = Edge.m_nHeight;
				Saved.m_nSlope = Edge.m_nSlope;
				Saved.m_nEdge = Edge.m_nEdge;
				Save.m_aEdges.push_back(Saved);
			}
			for (const SRoad& Road : m_aRoads[nIndex])
			{
				SSavedRoad Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_nHeight = Road.m_nHeight;
				Saved.m_nSlope = Road.m_nSlope;
				Saved.m_nRoadType = Road.m_nRoadType;
				Saved.m_nSupportType = Road.m_nSupportType;
				Save.m_aRoads.push_back(Saved);
			}
			for (const SPoolTile& Tile : m_aPoolTiles[nIndex])
			{
				SSavedPoolTile Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_nHeight = Tile.m_nHeight;
				Saved.m_nPoolID = Tile.m_nPoolID;
				Saved.m_nDepth = Tile.m_nDepth;
				Save.m_aPoolTiles.push_back(Saved);
			}
		}
	}

	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		SSavedPool Saved;
		Saved.m_nID = pPool->GetID();
		Saved.m_nPoolType = pPool->GetPoolType();
		Saved.m_sName = pPool->GetName();
		Saved.m_eState = pPool->GetState();
		Saved.m_fWater = pPool->GetWater()->m_fAmount;
		Saved.m_fDirt = pPool->GetWater()->m_fDirt;
		Save.m_aPools.push_back(Saved);
	}

	//everything is written, also what equals the defaults, so the file doesn't change its meaning when the defaults change
	json11::Json jSave;
	GetSaveSchema().Write(&Save, jSave, false);

	//into a new file first, so a failed write doesn't destroy the old save
	const std::wstring sWidePath = ToWide(sPath);
	const std::wstring sTempPath = sWidePath + L".tmp";
	MakeFolders(sWidePath);
	{
		std::ofstream File(sTempPath.c_str(), std::ios::binary);
		File << DumpSave(jSave);
		if (!File)
		{
			sError = "Can't write " + sPath + ".tmp";
			return false;
		}
	}
	if (!MoveFileExW(sTempPath.c_str(), sWidePath.c_str(), MOVEFILE_REPLACE_EXISTING))
	{
		sError = "Can't replace " + sPath;
		return false;
	}
	return true;
}

bool CTiledMap::LoadFromFile(const std::string& sPath, std::string& sError)
{
	//everything is checked before the map is changed
	std::ifstream File(ToWide(sPath).c_str(), std::ios::binary);
	if (!File)
	{
		sError = "Can't open " + sPath;
		return false;
	}
	const std::string sContent((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
	std::string sParseError;
	const json11::Json jSave = json11::Json::parse(sContent, sParseError);
	if (!sParseError.empty())
	{
		sError = sPath + " is not valid json: " + sParseError;
		return false;
	}

	SMapSave Save;
	if (!GetSaveSchema().Read(&Save, jSave))
	{
		sError = sPath + " has values of a wrong type";
		return false;
	}
	if (Save.m_nVersion < 1 || Save.m_nVersion > g_nSaveVersion)
	{
		sError = sPath + " has an unknown version: " + std::to_string(Save.m_nVersion);
		return false;
	}
	const int nWidth = Save.m_nWidth, nHeight = Save.m_nHeight;
	auto IsGrid = [&](const std::vector<std::vector<int>>& aRows, int nPerTile)
	{
		if ((int)aRows.size() != nHeight) return false;
		for (const std::vector<int>& aRow : aRows)
		{
			if ((int)aRow.size() != nWidth * nPerTile) return false;
		}
		return true;
	};
	if (nWidth <= 0 || nHeight <= 0 || !IsGrid(Save.m_aHeights, 4) || !IsGrid(Save.m_aGround, 1) || !IsGrid(Save.m_aWater, 1))
	{
		sError = sPath + " doesn't have a whole map in it";
		return false;
	}

	//the old map is gone from here. The guests aren't saved yet, the same number of new ones come
	const int nGuests = (int)m_Guests.GetCount();
	m_Guests.Clear();
	m_Renderer.ClearSelector();
	m_Renderer.ClearGhost();
	m_aTiles.clear();
	m_aObjects.clear();
	m_aEdges.clear();
	m_aRoads.clear();
	m_aPoolTiles.clear();
	m_aPools.clear();
	m_Renderer.m_aTiles.clear();
	SetSize({ nWidth, nHeight });

	m_aTileTypes = MakeLinks<CTileAsset>(Save.m_aTileTypes);
	m_aRoadTypes = MakeLinks<CRoadAsset>(Save.m_aRoadTypes);
	m_aSupportTypes = MakeLinks<CSupportAsset>(Save.m_aSupportTypes);
	m_aPoolTypes = MakeLinks<CPoolAsset>(Save.m_aPoolTypes);
	m_CliffType.SetName(Save.m_sCliffType);

	//the tools start again
	m_bDrawing = false;
	m_bLandDragged = false;
	m_nDrawnPool = 0;
	if (m_nRoadToBuild >= m_aRoadTypes.size()) m_nRoadToBuild = 0;
	if (m_nSupportToBuild >= m_aSupportTypes.size()) m_nSupportToBuild = 0;
	if (m_nPoolToBuild >= m_aPoolTypes.size()) m_nPoolToBuild = 0;
	if (m_nGroundToPaint >= m_aTileTypes.size()) m_nGroundToPaint = 0;

	//What doesn't fit (off the map, an unknown asset or type) is left out, and counted
	int nSkipped = 0;
	auto IsOnMap = [&](int x, int y) { return x >= 0 && x < nWidth && y >= 0 && y < nHeight; };

	for (int y = 0; y < nHeight; ++y)
	{
		for (int x = 0; x < nWidth; ++x)
		{
			STileData& Tile = m_aTiles[y * nWidth + x];
			for (int i = 0; i < 4; ++i) Tile.m_aHeights[i] = (std::max)(0, Save.m_aHeights[y][x * 4 + i]);
			const int nType = Save.m_aGround[y][x];
			Tile.m_nTileType = nType >= 0 && nType < (int)m_aTileTypes.size() ? (uint8_t)nType : 0;
			if (Tile.m_nTileType != nType) ++nSkipped;
			Tile.m_nWaterHeight = (std::max)(0, Save.m_aWater[y][x]);
			UpdateTileHeight(Tile);
		}
	}

	for (const SSavedObject& Saved : Save.m_aObjects)
	{
		const CAsset* pAsset = CDataStore::GetInstance().Get<CAsset>(Saved.m_sAsset);
		if (!pAsset || !IsOnMap(Saved.m_nX, Saved.m_nY))
		{
			++nSkipped;
			continue;
		}
		SPlacedObject Object;
		Object.m_pAsset = pAsset;
		Object.m_nHeight = Saved.m_nHeight;
		Object.m_nCorner = (uint8_t)(Saved.m_nCorner & 3);
		Object.m_nRotation = (uint8_t)(Saved.m_nRotation & 3);
		m_aObjects[Saved.m_nY * nWidth + Saved.m_nX].push_back(Object);
	}

	for (const SSavedEdge& Saved : Save.m_aEdges)
	{
		const CEdgeAsset* pAsset = CDataStore::GetInstance().Get<CEdgeAsset>(Saved.m_sAsset);
		if (!pAsset || !IsOnMap(Saved.m_nX, Saved.m_nY) || Saved.m_nSlope < -1 || Saved.m_nSlope > 1)
		{
			++nSkipped;
			continue;
		}
		SPlacedEdge Edge;
		Edge.m_pAsset = pAsset;
		Edge.m_nHeight = Saved.m_nHeight;
		Edge.m_nSlope = Saved.m_nSlope;
		Edge.m_nEdge = (uint8_t)(Saved.m_nEdge & 3);
		m_aEdges[Saved.m_nY * nWidth + Saved.m_nX].push_back(Edge);
	}

	for (const SSavedRoad& Saved : Save.m_aRoads)
	{
		if (!IsOnMap(Saved.m_nX, Saved.m_nY) || Saved.m_nSlope < -1 || Saved.m_nSlope > 3
			|| Saved.m_nRoadType < 0 || Saved.m_nRoadType >= (int)m_aRoadTypes.size()
			|| Saved.m_nSupportType < 0 || Saved.m_nSupportType >= (int)m_aSupportTypes.size())
		{
			++nSkipped;
			continue;
		}
		SRoad Road;
		Road.m_nHeight = Saved.m_nHeight;
		Road.m_nSlope = Saved.m_nSlope;
		Road.m_nRoadType = (uint8_t)Saved.m_nRoadType;
		Road.m_nSupportType = (uint8_t)Saved.m_nSupportType;
		m_aRoads[Saved.m_nY * nWidth + Saved.m_nX].push_back(Road);
	}

	m_nLastPoolID = 0;
	for (const SSavedPool& Saved : Save.m_aPools)
	{
		if (Saved.m_nID <= 0 || GetPool(Saved.m_nID) || Saved.m_nPoolType < 0 || Saved.m_nPoolType >= (int)m_aPoolTypes.size())
		{
			++nSkipped;
			continue;
		}
		m_aPools.push_back(std::make_unique<CPool>(Saved.m_nID, (uint8_t)Saved.m_nPoolType));
		CPool& Pool = *m_aPools.back();
		Pool.SetName(Saved.m_sName);
		Pool.Restore(Saved.m_eState, Saved.m_fWater, Saved.m_fDirt);
		m_nLastPoolID = (std::max)(m_nLastPoolID, Saved.m_nID);
	}

	for (const SSavedPoolTile& Saved : Save.m_aPoolTiles)
	{
		CPool* pPool = GetPool(Saved.m_nPoolID);
		if (!pPool || !IsOnMap(Saved.m_nX, Saved.m_nY) || Saved.m_nDepth < 0 || Saved.m_nDepth > 255)
		{
			++nSkipped;
			continue;
		}
		SPoolTile Tile;
		Tile.m_nHeight = Saved.m_nHeight;
		Tile.m_nPoolID = Saved.m_nPoolID;
		Tile.m_nDepth = (uint8_t)Saved.m_nDepth;
		m_aPoolTiles[Saved.m_nY * nWidth + Saved.m_nX].push_back(Tile);
		pPool->AddTile({ Saved.m_nX, Saved.m_nY });
		pPool->m_nHeight = Saved.m_nHeight;
	}

	//The sprites, after everything is there: the roads and pools look at their neighbours, the supports at what is below them.
	//The connections first, the terrain draws the roads and pools again with them.
	for (int y = 0; y < nHeight; ++y)
	{
		for (int x = 0; x < nWidth; ++x)
		{
			for (SRoad& Road : m_aRoads[y * nWidth + x]) Road.m_nConnections = GetRoadConnections(Road, { x,y });
			UpdatePoolTiles({ x,y });
		}
	}
	for (int y = 0; y < nHeight; ++y)
	{
		for (int x = 0; x < nWidth; ++x)
		{
			const IntVec vPos = { x,y };
			UpdateTerrainSprites(vPos);
			for (const SPlacedObject& Object : m_aObjects[y * nWidth + x])
			{
				m_Renderer.AddSprite(vPos, GetObjectSlot(Object), GetObjectSprite(Object));
			}
			for (const SPlacedEdge& Edge : m_aEdges[y * nWidth + x])
			{
				STileData Surface = m_aTiles[y * nWidth + x];
				Surface.m_aHeights[Edge.m_nEdge] = Edge.GetFirstHeight();
				Surface.m_aHeights[(Edge.m_nEdge + 1) % 4] = Edge.GetSecondHeight();
				m_Renderer.AddSprite(vPos, (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + Edge.m_nEdge), GetEdgeSprite(*Edge.m_pAsset, Edge.m_nEdge, Surface));
			}
		}
	}

	m_aWalkChunks.clear(); //everything is made again
	m_bWalkMapChanged = true;
	AddGuests(nGuests);

	if (nSkipped > 0)
	{
		sError = std::to_string(nSkipped) + " things in " + sPath + " didn't fit the map or the assets, they were left out";
	}
	return true;
}
