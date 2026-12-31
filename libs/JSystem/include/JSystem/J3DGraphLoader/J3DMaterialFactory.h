#ifndef J3DMATERIALFACTORY_H
#define J3DMATERIALFACTORY_H

#include "JSystem/J3DGraphBase/J3DMatBlock.h"
#include "JSystem/J3DGraphLoader/J3DModelLoader.h"
#include <gx.h>

class J3DMaterial;

#define MAX_TEXTURES 8

/**
 * @ingroup jsystem-j3d
 * 
 */
struct J3DMaterialInitData {
    /* 0x000 */ u8 mMaterialMode;
    /* 0x001 */ u8 mCullModeIdx;
    /* 0x002 */ u8 mColorChanNumIdx;
    /* 0x003 */ u8 mTexGenNumIdx;
    /* 0x004 */ u8 mTevStageNumIdx;
    /* 0x005 */ u8 mZCompLocIdx;
    /* 0x006 */ u8 mZModeIdx;
    /* 0x007 */ u8 mDitherIdx;
    /* 0x008 */ BE(u16) mMatColorIdx[2];
    /* 0x00C */ BE(u16) mColorChanIdx[4];
    /* 0x014 */ BE(u16) mAmbColorIdx[2];
    /* 0x018 */ u8 field_0x018[0x10];
    /* 0x028 */ BE(u16) mTexCoordIdx[MAX_TEXTURES];
    /* 0x038 */ u8 field_0x038[0x10];
    /* 0x048 */ BE(u16) mTexMtxIdx[MAX_TEXTURES];
    /* 0x058 */ u8 field_0x058[0x2c];
    /* 0x084 */ BE(u16) mTexNoIdx[MAX_TEXTURES];
    /* 0x094 */ BE(u16) mTevKColorIdx[4];
    /* 0x09C */ u8 mTevKColorSel[0x10];
    /* 0x0AC */ u8 mTevKAlphaSel[0x10];
    /* 0x0BC */ BE(u16) mTevOrderIdx[0x10];
    /* 0x0DC */ BE(u16) mTevColorIdx[4];
    /* 0x0E4 */ BE(u16) mTevStageIdx[0x10];
    /* 0x104 */ BE(u16) mTevSwapModeIdx[0x10];
    /* 0x124 */ BE(u16) mTevSwapModeTableIdx[4];
    /* 0x12C */ u8 field_0x12c[0x18];
    /* 0x144 */ BE(u16) mFogIdx;
    /* 0x146 */ BE(u16) mAlphaCompIdx;
    /* 0x148 */ BE(u16) mBlendIdx;
    /* 0x14A */ BE(u16) mNBTScaleIdx;
}; // size 0x14C

#if DUSK_TPHD
struct J3DMaterialInitData_v4 : J3DMaterialInitData {
    /* 0x14C */ BE(u16) mPolygonOffsetIdx;
}; // size 0x14E
#endif

/**
 * @ingroup jsystem-j3d
 * 
 */
struct J3DIndInitData {
    /* 0x000 */ bool mEnabled;
    /* 0x001 */ u8 mIndTexStageNum;
    /* 0x002 */ u8 field_0x002[2];
    /* 0x004 */ J3DIndTexOrderInfo mIndTexOrderInfo[3];
    /* 0x010 */ u8 field_0x010[4];
    /* 0x014 */ J3DIndTexMtxInfo mIndTexMtxInfo[3];
    /* 0x068 */ J3DIndTexCoordScaleInfo mIndTexCoordScaleInfo[3];
    /* 0x074 */ u8 field_0x074[4];
    /* 0x078 */ J3DIndTevStageInfo mIndTevStageInfo[0x10];
}; // size 0x138

/**
 * @ingroup jsystem-j3d
 * 
 */
struct J3DPatchingInfo {
    /* 0x0 */ BE(u16) mMatColorOffset;
    /* 0x2 */ BE(u16) mColorChanOffset;
    /* 0x4 */ BE(u16) mTexMtxOffset;
    /* 0x6 */ BE(u16) mTexNoOffset;
    /* 0x8 */ BE(u16) mTevRegOffset;
    /* 0xA */ BE(u16) mFogOffset;
    /* 0xC */ u8 field_0xc[4];
}; // size 0x10

/**
 * @ingroup jsystem-j3d
 * 
 */
struct J3DDisplayListInit {
    /* 0x0 */ BE(u32) mOffset;
    /* 0x4 */ BE(u32) field_0x4;
}; // size 8

struct J3DTexCoord2Info;
class J3DCurrentMtxInfo;

/**
 * @ingroup jsystem-j3d
 * 
 */
class J3DMaterialFactory {
public:
    enum MaterialType {
        MATERIAL_TYPE_NORMAL = 0,
        MATERIAL_TYPE_LOCKED = 1,
        MATERIAL_TYPE_PATCHED = 2,
    };

    J3DMaterialFactory(J3DMaterialDLBlock const&);
    J3DMaterialFactory(J3DMaterialBlock const&);
    u16 countUniqueMaterials();
    u32 countTexGens(int) const;
    u32 countStages(int) const;
    J3DMaterial* create(J3DMaterial*, MaterialType, int, u32) const;
    J3DMaterial* createNormalMaterial(J3DMaterial*, int, u32) const;
    J3DMaterial* createPatchedMaterial(J3DMaterial*, int, u32) const;
    void modifyPatchedCurrentMtx(J3DMaterial*, int) const;
    J3DMaterial* createLockedMaterial(J3DMaterial*, int, u32) const;
    u32 calcSize(J3DMaterial*, MaterialType, int, u32) const;
    u32 calcSizeNormalMaterial(J3DMaterial*, int, u32) const;
    u32 calcSizePatchedMaterial(J3DMaterial*, int, u32) const;
    u32 calcSizeLockedMaterial(J3DMaterial*, int, u32) const;
    J3DGXColor newMatColor(int, int) const;
    const u8 newColorChanNum(int) const;
    J3DColorChan newColorChan(int, int) const;
    J3DGXColor newAmbColor(int, int) const;
    u32 newTexGenNum(int) const;
    J3DTexCoord newTexCoord(int, int) const;
    J3DTexMtx* newTexMtx(int, int) const;
    u8 newCullMode(int) const;
    u16 newTexNo(int, int) const;
    J3DTevOrder newTevOrder(int, int) const;
    J3DGXColorS10 newTevColor(int, int) const;
    J3DGXColor newTevKColor(int, int) const;
    const u8 newTevStageNum(int) const;
    J3DTevStage newTevStage(int, int) const;
    J3DTevSwapModeTable newTevSwapModeTable(int, int) const;
    u8 newIndTexStageNum(int) const;
    J3DIndTexOrder newIndTexOrder(int, int) const;
    J3DIndTexMtx newIndTexMtx(int, int) const;
    J3DIndTevStage newIndTevStage(int, int) const;
    J3DIndTexCoordScale newIndTexCoordScale(int, int) const;
    J3DFog newFog(int) const;
    J3DAlphaComp newAlphaComp(int) const;
    J3DBlend newBlend(int) const;
    J3DZMode newZMode(int) const;
    const u8 newZCompLoc(int) const;
    const u8 newDither(int) const;
    J3DNBTScale newNBTScale(int) const;

#if DUSK_TPHD
    J3DPolygonOffset newPolygonOffset(int) const;
    J3DMaterialInitData* getMaterialInitData(u16) const;
#endif

    u16 getMaterialID(int idx) const { return mpMaterialID[idx]; }

#if DUSK_TPHD
    u8 getMaterialMode(int idx) const { return getMaterialInitData(idx)->mMaterialMode; }
#else
    u8 getMaterialMode(int idx) const { return mpMaterialInitData[mpMaterialID[idx]].mMaterialMode; }
#endif

#if DUSK_TPHD
    /* 0x00 */ u16 mVersion;
#endif
    /* 0x00 */ u16 mMaterialNum;
    /* 0x04 */ J3DMaterialInitData* mpMaterialInitData;
    /* 0x08 */ BE(u16)* mpMaterialID;
    /* 0x0C */ J3DIndInitData* mpIndInitData;
    /* 0x10 */ GXColor* mpMatColor;
    /* 0x14 */ u8* mpColorChanNum;
    /* 0x18 */ J3DColorChanInfo* mpColorChanInfo;
    /* 0x1C */ GXColor* mpAmbColor;
    /* 0x20 */ J3DLightInfo* mpLightInfo;
    /* 0x24 */ u8* mpTexGenNum;
    /* 0x28 */ J3DTexCoordInfo* mpTexCoordInfo;
    /* 0x2C */ J3DTexCoord2Info* mpTexCoord2Info;
    /* 0x30 */ J3DTexMtxInfo* mpTexMtxInfo;
    /* 0x34 */ J3DTexMtxInfo* field_0x34;
    /* 0x38 */ BE(u16)* mpTexNo;
    /* 0x3C */ BE(GXCullMode)* mpCullMode;
    /* 0x40 */ J3DTevOrderInfo* mpTevOrderInfo;
    /* 0x44 */ BE(GXColorS10)* mpTevColor;
    /* 0x48 */ GXColor* mpTevKColor;
    /* 0x4C */ u8* mpTevStageNum;
    /* 0x50 */ J3DTevStageInfo* mpTevStageInfo;
    /* 0x54 */ J3DTevSwapModeInfo* mpTevSwapModeInfo;
    /* 0x58 */ J3DTevSwapModeTableInfo* mpTevSwapModeTableInfo;
    /* 0x5C */ J3DFogInfo* mpFogInfo;
    /* 0x60 */ J3DAlphaCompInfo* mpAlphaCompInfo;
    /* 0x64 */ J3DBlendInfo* mpBlendInfo;
    /* 0x68 */ J3DZModeInfo* mpZModeInfo;
    /* 0x6C */ u8* mpZCompLoc;
    /* 0x70 */ u8* mpDither;
    /* 0x74 */ J3DNBTScaleInfo* mpNBTScaleInfo;
#if DUSK_TPHD
    /* 0x7C */ J3DPolygonOffset* mpPolygonOffsetInfo;
#endif
    /* 0x78 */ J3DDisplayListInit* mpDisplayListInit;
    /* 0x7C */ J3DPatchingInfo* mpPatchingInfo;
    /* 0x80 */ J3DCurrentMtxInfo* mpCurrentMtxInfo;
    /* 0x84 */ u8* mpMaterialMode;
};

#endif /* J3DMATERIALFACTORY_H */
