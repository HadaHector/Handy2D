#include "Guests.h"
#include "TiledMap.h"
#include <climits>

namespace
{
	const float g_fGuestSpeed = 0.7f; //tiles per second
	const char* g_sGuestImage = "resources/guests/guests.png"; //the looks of the guests side by side
	const IntVec g_vGuestSize = { 10,24 };
	const int g_nGuestLooks = 4;
}

void SGuestList::Clear()
{
	*this = SGuestList();
}

void SGuestList::Add(Vec vPos, int nLevel, uint8_t nLook)
{
	m_aPos.push_back(vPos);
	m_aTarget.push_back(vPos);
	m_aLevel.push_back((int16_t)nLevel);
	m_aTargetLevel.push_back((int16_t)nLevel);
	m_aDirection.push_back(-1);
	m_aWait.push_back(0);
	m_aLook.push_back(nLook);
	m_aDestination.push_back(-1);
	m_aSlack.push_back(0);
	m_aLane.push_back(0);
	m_aVisits.push_back(0);
}

void SGuestList::Remove(size_t nGuest)
{
	auto RemoveFrom = [nGuest](auto& aValues)
	{
		aValues[nGuest] = aValues.back();
		aValues.pop_back();
	};
	RemoveFrom(m_aPos);
	RemoveFrom(m_aTarget);
	RemoveFrom(m_aLevel);
	RemoveFrom(m_aTargetLevel);
	RemoveFrom(m_aDirection);
	RemoveFrom(m_aWait);
	RemoveFrom(m_aLook);
	RemoveFrom(m_aDestination);
	RemoveFrom(m_aSlack);
	RemoveFrom(m_aLane);
	RemoveFrom(m_aVisits);
}

void CGuests::PickDestination(size_t nGuest)
{
	m_List.m_aDestination[nGuest] = -1;
	const Vec vPos = m_List.m_aPos[nGuest];
	const int nIndex = m_WalkMap.GetSurfaceIndex({ (int)std::floor(vPos.x), (int)std::floor(vPos.y) }, m_List.m_aLevel[nGuest]);
	if (nIndex < 0) return;
	auto CanGo = [&](int nDestination)
	{
		const std::vector<uint16_t>& aDistance = m_WalkMap.GetDestinations()[nDestination].m_aDistance;
		return nIndex < (int)aDistance.size() && aDistance[nIndex] != 0 && aDistance[nIndex] != 0xFFFF;
	};
	auto GoTo = [&](int nDestination)
	{
		m_List.m_aDestination[nGuest] = (int16_t)nDestination;
		m_List.m_aSlack[nGuest] = (uint8_t)std::uniform_int_distribution<int>(0, 6)(m_Random);
	};

	//a few tries, the ones it can't get to or is at already are skipped
	if (m_List.m_aVisits[nGuest] > 0 && !m_WalkMap.GetDestinations().empty())
	{
		for (int nTry = 0; nTry < 4; ++nTry)
		{
			const int nDestination = std::uniform_int_distribution<int>(0, (int)m_WalkMap.GetDestinations().size() - 1)(m_Random);
			if (m_WalkMap.GetDestinations()[nDestination].m_bExit || !CanGo(nDestination)) continue;
			--m_List.m_aVisits[nGuest];
			GoTo(nDestination);
			return;
		}
	}

	//it has seen enough, or it found nothing to go to: it leaves
	if (m_WalkMap.GetExitDestination() >= 0 && CanGo(m_WalkMap.GetExitDestination())) GoTo(m_WalkMap.GetExitDestination());
}

void CGuests::Add(int nCount)
{

	//the images are shared by all the guests
	if (m_Renderer.m_aGuestLooks.empty())
	{
		const STextureRef Texture = CTexture::LoadTexture(g_sGuestImage, "", true);
		for (int nLook = 0; nLook < g_nGuestLooks; ++nLook)
		{
			std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
			pSprite->SetTexture(Texture);
			pSprite->SetSourceRect(IntRect(nLook * g_vGuestSize.x, 0, g_vGuestSize.x, g_vGuestSize.y));
			pSprite->SetSize(Vec((float)g_vGuestSize.x, (float)g_vGuestSize.y));
			m_Renderer.m_aGuestLooks.push_back(pSprite);
		}
	}

	if (m_WalkMap.GetExitDestination() < 0) return;
	const std::vector<std::pair<IntVec, int>> aPlaces = m_WalkMap.GetDestinations()[m_WalkMap.GetExitDestination()].m_aPlaces;
	if (aPlaces.empty()) return;
	std::uniform_real_distribution<float> Offset(0.2f, 0.8f);
	for (int n = 0; n < nCount; ++n)
	{
		const std::pair<IntVec, int>& Place = aPlaces[std::uniform_int_distribution<size_t>(0, aPlaces.size() - 1)(m_Random)];
		const Vec vPos(Place.first.x + Offset(m_Random), Place.first.y + Offset(m_Random));
		m_List.Add(vPos, Place.second, (uint8_t)std::uniform_int_distribution<int>(0, g_nGuestLooks - 1)(m_Random));
		m_List.m_aVisits.back() = (uint8_t)std::uniform_int_distribution<int>(2, 5)(m_Random);
		m_List.m_aLane.back() = std::uniform_real_distribution<float>(-0.25f, 0.25f)(m_Random);
		PickDestination(m_List.GetCount() - 1);
	}
}

bool CGuests::PickTarget(size_t nGuest)
{
	const Vec vPos = m_List.m_aPos[nGuest];
	const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
	const int nLevel = m_List.m_aLevel[nGuest];
	const SWalkSurface* pSurface = m_WalkMap.FindSurface(vTile, nLevel);
	std::uniform_real_distribution<float> Chance(0, 1);
	auto Random = [this](int nCount) { return std::uniform_int_distribution<int>(0, nCount - 1)(m_Random); };
	if (!pSurface)
	{
		m_List.m_aWait[nGuest] = 1;
		return true;
	}

	//how far it is from its destination
	const uint16_t nFar = 0xFFFF;
	const int nDestination = m_List.m_aDestination[nGuest];
	const std::vector<uint16_t>* pField = nDestination >= 0 && nDestination < (int)m_WalkMap.GetDestinations().size() ? &m_WalkMap.GetDestinations()[nDestination].m_aDistance : nullptr;
	auto GetDistance = [&](IntVec vPos, int nLevel)
	{
		const int nIndex = m_WalkMap.GetSurfaceIndex(vPos, nLevel);
		return pField && nIndex >= 0 && nIndex < (int)pField->size() ? (*pField)[nIndex] : nFar;
	};
	const uint16_t nHere = GetDistance(vTile, nLevel);
	if (pField && nHere == 0)
	{
		if (m_WalkMap.GetDestinations()[nDestination].m_bExit) return false; //it leaves
		//it is there: it stays for a while, then goes somewhere else
		m_List.m_aWait[nGuest] = std::uniform_real_distribution<float>(2, 6)(m_Random);
		PickDestination(nGuest);
		return true;
	}

	const int nLast = m_List.m_aDirection[nGuest];
	const int nBack = nLast == -1 ? -1 : (nLast + 2) % 4;
	int nEdge = -1;
	if (nHere != nFar)
	{
		//On the way: a step that gets closer. On a wide road or a plaza there are usually two of these, it likes to go on straight,
		//so the guests stay in their lanes and spread over the road. Sometimes it goes out of the shortest way a bit, while its slack lasts
		if (Chance(m_Random) < 0.03f)
		{
			m_List.m_aWait[nGuest] = std::uniform_real_distribution<float>(1, 3)(m_Random);
			return true;
		}
		int aCloser[4], aOther[4];
		int nCloser = 0, nOther = 0;
		int aCrowd[4] = {};
		for (int i = 0; i < 4; ++i)
		{
			if (!pSurface->HasLink(i)) continue;
			const IntVec vNext = vTile + g_aWalkDirections[i];
			const uint16_t nNext = GetDistance(vNext, pSurface->m_aNextLevel[i]);
			const int nIndex = m_WalkMap.GetSurfaceIndex(vNext, pSurface->m_aNextLevel[i]);
			aCrowd[i] = nIndex >= 0 && nIndex < (int)m_aSurfaceCrowd.size() ? m_aSurfaceCrowd[nIndex] : 0;
			if (nNext < nHere) aCloser[nCloser++] = i;
			else if (nNext != nFar && i != nBack) aOther[nOther++] = i;
		}

		//The crowd cost: a step is chosen by a weight that gets smaller fast with the guests on that tile,
		//going on straight weighs more, so the guests keep their lanes unless their lane is crowded
		auto PickByCrowd = [&](const int* aEdges, int nEdges)
		{
			float aWeights[4];
			float fSum = 0;
			for (int k = 0; k < nEdges; ++k)
			{
				const float fFree = 1.f / (1 + aCrowd[aEdges[k]]);
				aWeights[k] = fFree * fFree * (aEdges[k] == nLast ? 3.f : aEdges[k] == nBack ? 0.2f : 1.f);
				fSum += aWeights[k];
			}
			float fPick = std::uniform_real_distribution<float>(0, fSum)(m_Random);
			for (int k = 0; k < nEdges; ++k)
			{
				fPick -= aWeights[k];
				if (fPick <= 0) return aEdges[k];
			}
			return aEdges[nEdges - 1];
		};
		int nLeastCrowd = INT_MAX, nLeastOther = INT_MAX;
		for (int k = 0; k < nCloser; ++k) nLeastCrowd = (std::min)(nLeastCrowd, aCrowd[aCloser[k]]);
		for (int k = 0; k < nOther; ++k) nLeastOther = (std::min)(nLeastOther, aCrowd[aOther[k]]);
		//a step out of the way: sometimes, or more often when the way on is crowded and the side is not
		const bool bAvoid = nOther > 0 && nCloser > 0 && nLeastCrowd >= 3 && nLeastOther + 2 <= nLeastCrowd;
		if (nOther > 0 && m_List.m_aSlack[nGuest] >= 2 && Chance(m_Random) < (bAvoid ? 0.5f : 0.15f))
		{
			nEdge = PickByCrowd(aOther, nOther);
			m_List.m_aSlack[nGuest] -= 2; //one step away and one back
		}
		else if (nCloser > 0)
		{
			nEdge = PickByCrowd(aCloser, nCloser);
		}
	}
	else
	{
		//no destination, or no way there: it walks around, and sometimes chooses an other place
		if (Chance(m_Random) < 0.1f) PickDestination(nGuest);
		if (Chance(m_Random) < 0.15f)
		{
			m_List.m_aWait[nGuest] = std::uniform_real_distribution<float>(1, 4)(m_Random);
			return true;
		}
		int aEdges[4];
		int nEdges = 0;
		for (int i = 0; i < 4; ++i)
		{
			if (pSurface->HasLink(i)) aEdges[nEdges++] = i;
		}
		if (nEdges > 0)
		{
			//it likes to go on straight, and rarely turns back
			nEdge = aEdges[Random(nEdges)];
			if (nLast != -1 && pSurface->HasLink(nLast) && Chance(m_Random) < 0.6f) nEdge = nLast;
			else if (nEdge == nBack && nEdges > 1) nEdge = aEdges[Random(nEdges)];
		}
	}
	if (nEdge == -1)
	{
		m_List.m_aWait[nGuest] = 1;
		return true;
	}
	m_List.m_aDirection[nGuest] = (int8_t)nEdge;

	//A point of the next tile in its lane: somewhere along the way, and to the side by its lane, so the guests don't walk in one line.
	//From a point inside this tile the way goes over the shared edge only, not through a third tile
	const IntVec vDirection = g_aWalkDirections[nEdge];
	const float fAlong = std::uniform_real_distribution<float>(0.25f, 0.75f)(m_Random);
	const float fSide = (std::min)((std::max)(0.5f + m_List.m_aLane[nGuest] + std::uniform_real_distribution<float>(-0.1f, 0.1f)(m_Random), 0.15f), 0.85f);
	Vec vInTile; //right of the direction (x,y) is (-y,x)
	switch (nEdge)
	{
	case 0: vInTile = Vec(fSide, fAlong); break;
	case 1: vInTile = Vec(fAlong, fSide); break;
	case 2: vInTile = Vec(1 - fSide, fAlong); break;
	default: vInTile = Vec(fAlong, 1 - fSide); break;
	}
	const IntVec vNext = vTile + vDirection;
	m_List.m_aTarget[nGuest] = Vec(vNext.x + vInTile.x, vNext.y + vInTile.y);
	m_List.m_aTargetLevel[nGuest] = pSurface->m_aNextLevel[nEdge];
	return true;
}

void CGuests::CountCrowd()
{
	const IntVec vSize = m_WalkMap.GetSize();
	//where they are, and where they go: the ones coming there will be there soon
	m_aSurfaceCrowd.assign(m_WalkMap.GetSurfaceCount(), 0);
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		const Vec vPos = m_List.m_aPos[i], vTarget = m_List.m_aTarget[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const IntVec vTargetTile = { (int)std::floor(vTarget.x), (int)std::floor(vTarget.y) };
		const int nIndex = m_WalkMap.GetSurfaceIndex(vTile, m_List.m_aLevel[i]);
		if (nIndex >= 0 && m_aSurfaceCrowd[nIndex] < 0xFFFF) ++m_aSurfaceCrowd[nIndex];
		if (vTargetTile == vTile) continue;
		const int nTarget = m_WalkMap.GetSurfaceIndex(vTargetTile, m_List.m_aTargetLevel[i]);
		if (nTarget >= 0 && m_aSurfaceCrowd[nTarget] < 0xFFFF) ++m_aSurfaceCrowd[nTarget];
	}

	//the guests by tiles: counted on each tile, the starts are the sums of the counts before, then they are put to their places
	const int nTiles = vSize.x * vSize.y;
	const int nCount = (int)m_List.GetCount();
	m_aBucketStart.assign(nTiles + 1, 0);
	m_aBucketGuests.resize(nCount);
	std::vector<int> aTiles(nCount);
	for (int i = 0; i < nCount; ++i)
	{
		const Vec vPos = m_List.m_aPos[i];
		const int x = (std::min)((std::max)((int)std::floor(vPos.x), 0), vSize.x - 1);
		const int y = (std::min)((std::max)((int)std::floor(vPos.y), 0), vSize.y - 1);
		aTiles[i] = y * vSize.x + x;
		++m_aBucketStart[aTiles[i] + 1];
	}
	for (int n = 0; n < nTiles; ++n) m_aBucketStart[n + 1] += m_aBucketStart[n];
	std::vector<int> aNext(m_aBucketStart.begin(), m_aBucketStart.end() - 1);
	for (int i = 0; i < nCount; ++i) m_aBucketGuests[aNext[aTiles[i]]++] = i;
}

void CGuests::Separate(float fFrame)
{
	const IntVec vSize = m_WalkMap.GetSize();
	//Each guest looks at the ones on its tile and the 8 around it, on the same level, and steps away from the ones that are too close.
	//A push never takes it to an other tile, so it stays on its road
	const float fRadius = 0.25f; //in tiles
	const float fPush = 0.8f * fFrame; //tiles per second, when they are at the same place
	const int nMaxLooks = 24; //in a big crowd it doesn't look at everyone
	const int nCount = (int)m_List.GetCount();
	if ((int)m_aBucketGuests.size() != nCount) return;
	for (int i = 0; i < nCount; ++i)
	{
		Vec& vPos = m_List.m_aPos[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const int nLevel = m_List.m_aLevel[i];
		float fPushX = 0, fPushY = 0;
		int nLooks = 0;
		for (int dy = -1; dy <= 1 && nLooks < nMaxLooks; ++dy)
		{
			for (int dx = -1; dx <= 1 && nLooks < nMaxLooks; ++dx)
			{
				const IntVec vOther = vTile + IntVec(dx, dy);
				if (vOther.x < 0 || vOther.x >= vSize.x || vOther.y < 0 || vOther.y >= vSize.y) continue;
				const int nTile = vOther.y * vSize.x + vOther.x;
				for (int b = m_aBucketStart[nTile]; b < m_aBucketStart[nTile + 1] && nLooks < nMaxLooks; ++b)
				{
					const int j = m_aBucketGuests[b];
					if (j == i || m_List.m_aLevel[j] != nLevel) continue;
					++nLooks;
					float ox = vPos.x - m_List.m_aPos[j].x, oy = vPos.y - m_List.m_aPos[j].y;
					float fDistance = std::sqrt(ox * ox + oy * oy);
					if (fDistance >= fRadius) continue;
					if (fDistance < 0.001f)
					{
						//at the same place: they go to opposite sides, by their index
						const float fAngle = (float)((i < j ? i : j) % 8) * 0.785f;
						ox = std::cos(fAngle) * (i < j ? 1.f : -1.f);
						oy = std::sin(fAngle) * (i < j ? 1.f : -1.f);
						fDistance = 1;
					}
					const float fStrength = (fRadius - (std::min)(fDistance, fRadius)) / fRadius;
					fPushX += ox / fDistance * fStrength;
					fPushY += oy / fDistance * fStrength;
				}
			}
		}
		if (fPushX == 0 && fPushY == 0) continue;
		const float fLength = std::sqrt(fPushX * fPushX + fPushY * fPushY);
		const float fScale = fPush * (std::min)(fLength, 1.f) / fLength;
		//a push that would take it over an edge is dropped on that axis, its own walking still can
		const float x = vPos.x + fPushX * fScale, y = vPos.y + fPushY * fScale;
		if ((int)std::floor(x) == vTile.x) vPos.x = x;
		if ((int)std::floor(y) == vTile.y) vPos.y = y;
	}
}

void CGuests::Update(float fFrame)
{
	if (fFrame <= 0)
	{
		//paused: they only have to be drawn
		Show();
		return;
	}

	//new guests come at the exits
	m_fArrival += m_fArrivalRate * fFrame;
	if (m_fArrival >= 1)
	{
		const int nNew = (int)m_fArrival;
		m_fArrival -= nNew;
		Add(nNew);
	}
	CountCrowd();

	std::vector<size_t> aLeaving;
	const float fStep = g_fGuestSpeed * fFrame;
	const size_t nCount = m_List.GetCount();
	for (size_t i = 0; i < nCount; ++i)
	{
		if (m_List.m_aWait[i] > 0)
		{
			m_List.m_aWait[i] -= fFrame;
			continue;
		}

		Vec& vPos = m_List.m_aPos[i];
		const Vec vTarget = m_List.m_aTarget[i];
		const float dx = vTarget.x - vPos.x, dy = vTarget.y - vPos.y;
		const float fDistance = std::sqrt(dx * dx + dy * dy);
		const IntVec vOldTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		if (fDistance <= fStep)
		{
			vPos = vTarget;
			m_List.m_aLevel[i] = m_List.m_aTargetLevel[i];
			if (!PickTarget(i)) aLeaving.push_back(i);
		}
		else
		{
			vPos = Vec(vPos.x + dx / fDistance * fStep, vPos.y + dy / fDistance * fStep);
			//over the edge it is on the surface of the target
			if (IntVec((int)std::floor(vPos.x), (int)std::floor(vPos.y)) != vOldTile) m_List.m_aLevel[i] = m_List.m_aTargetLevel[i];
		}
	}

	//from the back, so the ones moved to their places are not on the list any more
	for (auto it = aLeaving.rbegin(); it != aLeaving.rend(); ++it) m_List.Remove(*it);
	if (!aLeaving.empty()) CountCrowd(); //the buckets have the old indices

	Separate(fFrame);
	Show();
}

void CGuests::Show()
{
	const IntVec vSize = m_WalkMap.GetSize();
	//sorted by tiles: count them on each tile, the starts are the sums of the counts before, then they are put to their places
	const int nTiles = vSize.x * vSize.y;
	const size_t nCount = m_List.GetCount();
	std::vector<int>& aStart = m_Renderer.m_aGuestTileStart;
	aStart.assign(nTiles + 1, 0);
	std::vector<int> aTiles(nCount);
	for (size_t i = 0; i < nCount; ++i)
	{
		const Vec vPos = m_List.m_aPos[i];
		const int x = (std::min)((std::max)((int)std::floor(vPos.x), 0), vSize.x - 1);
		const int y = (std::min)((std::max)((int)std::floor(vPos.y), 0), vSize.y - 1);
		aTiles[i] = y * vSize.x + x;
		++aStart[aTiles[i] + 1];
	}
	for (int n = 0; n < nTiles; ++n) aStart[n + 1] += aStart[n];

	std::vector<SGuestSprite>& aSprites = m_Renderer.m_aGuestSprites;
	aSprites.resize(nCount);
	std::vector<int> aNext(aStart.begin(), aStart.end() - 1);
	for (size_t i = 0; i < nCount; ++i)
	{
		const int nTile = aTiles[i];
		const Vec vPos = m_List.m_aPos[i];
		const float u = vPos.x - (nTile % vSize.x), v = vPos.y - (nTile / vSize.x);
		const SWalkSurface* pSurface = m_WalkMap.FindSurface({ nTile % vSize.x, nTile / vSize.x }, m_List.m_aLevel[i]);

		SGuestSprite& Sprite = aSprites[aNext[nTile]++];
		Sprite.m_fX = u;
		Sprite.m_fY = v;
		Sprite.m_nHeight = (int)std::lround((pSurface ? pSurface->GetHeight(u, v) : m_List.m_aLevel[i]) * 16);
		Sprite.m_nLook = m_List.m_aLook[i];
	}
}

void CGuests::OnWalkMapChanged()
{
	//the guests whose road is gone go to an other one, the ones whose target is gone choose again
	std::vector<std::pair<IntVec, int>> aPlaces;
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		const Vec vPos = m_List.m_aPos[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const Vec vTarget = m_List.m_aTarget[i];
		const IntVec vTargetTile = { (int)std::floor(vTarget.x), (int)std::floor(vTarget.y) };
		const SWalkSurface* pSurface = m_WalkMap.FindSurface(vTile, m_List.m_aLevel[i]);
		if (!pSurface)
		{
			if (aPlaces.empty()) aPlaces = m_WalkMap.GetPlaces();
			if (aPlaces.empty()) break;
			const std::pair<IntVec, int>& Place = aPlaces[std::uniform_int_distribution<size_t>(0, aPlaces.size() - 1)(m_Random)];
			std::uniform_real_distribution<float> Offset(0.2f, 0.8f);
			m_List.m_aPos[i] = Vec(Place.first.x + Offset(m_Random), Place.first.y + Offset(m_Random));
			m_List.m_aLevel[i] = (int16_t)Place.second;
			m_List.m_aTarget[i] = m_List.m_aPos[i];
			m_List.m_aTargetLevel[i] = (int16_t)Place.second;
			m_List.m_aDirection[i] = -1;
		}
		else if (vTargetTile != vTile)
		{
			//the link it is walking over can be gone
			int nEdge = -1;
			for (int k = 0; k < 4; ++k)
			{
				if (vTile + g_aWalkDirections[k] == vTargetTile) nEdge = k;
			}
			if (nEdge == -1 || !pSurface->HasLink(nEdge) || pSurface->m_aNextLevel[nEdge] != m_List.m_aTargetLevel[i])
			{
				m_List.m_aTarget[i] = vPos;
				m_List.m_aTargetLevel[i] = m_List.m_aLevel[i];
			}
		}
	}
}
