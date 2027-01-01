/**
 * f_op_actor_mng.cpp
 * Actor Manager
 */

#if TARGET_PC
#define PROCS_DUMP_NAMES 1
#include "f_pc/f_pc_name.h"
#endif

#include "d/dolzel.h" // IWYU pragma: keep

#include "JSystem/J3DGraphBase/J3DMaterial.h"
#include "JSystem/JHostIO/JORServer.h"
#include "JSystem/JKernel/JKRExpHeap.h"
#include "JSystem/JKernel/JKRSolidHeap.h"
#include "SSystem/SComponent/c_malloc.h"
#include "SSystem/SComponent/c_math.h"
#include "d/actor/d_a_obj_carry.h"
#include "d/actor/d_a_player.h"
#include "d/actor/d_a_tag_stream.h"
#include "d/d_item.h"
#include "d/d_path.h"
#include "d/d_s_play.h"
#include "d/d_debug_viewer.h"
#include "f_op/f_op_actor_mng.h"
#include "f_op/f_op_camera_mng.h"
#include "f_op/f_op_scene_mng.h"
#include "m_Do/m_Do_lib.h"
#include <cstring>

#include "dusk/tphd/assets.hpp"

#define MAKE_ITEM_PARAMS(itemNo, itemBitNo, param_2, param_3)                                      \
    ((itemNo & 0xFF) << 0x0 | (itemBitNo & 0xFF) << 0x8 | (param_2 & 0xFF) << 0x10 | (param_3 & 0xF) << 0x18)

class l_HIO : public JORReflexible {
public:
    ~l_HIO() {
        #if DEBUG
        erase();
        #endif
    }

    #if DEBUG
    l_HIO() {
        mId = -1;
    }

    void entry() {
        if (mId < 0) {
            mId = mDoHIO_CREATE_CHILD("アクターマネージャ", this);
        }
    }

    void erase() {
        if (mId >= 0) {
            mDoHIO_DELETE_CHILD(mId);
            mId = -1;
        }
    }

    void listenPropertyEvent(const JORPropertyEvent*);
    void genMessage(JORMContext*);
    #endif

    #if DEBUG
    /* 0x4 */ s8 mId;
    #endif
};

#if DEBUG
void l_HIO::genMessage(JORMContext* mctx) {
    mctx->genLabel("アクターソリッドヒープ用プリント表示制御", 0);
    mctx->genCheckBox("HeapAdjustEntry(ぴったりサイズで格納しようとします)", &fopAcM::HeapAdjustEntry, 0x1);
    mctx->genCheckBox("HeapAdjustVerbose(アジャストの情報を表示します)", &fopAcM::HeapAdjustVerbose, 0x1);
    mctx->genCheckBox("HeapAdjustQuiet(アジャストの情報を表示しません)", &fopAcM::HeapAdjustQuiet, 0x1);
    mctx->genCheckBox("HeapDummyCreate(調査のため、ダミー領域に一度格納します)", &fopAcM::HeapDummyCreate, 0x1);
    mctx->genCheckBox("mDoExt::HeapAdjustVerbose(mDoExtのほうでアジャストの情報を表示します)",
                      &mDoExt::HeapAdjustVerbose, 0x1);
    mctx->genCheckBox("mDoExt::HeapAdjustQuiet(mDoExtのほうでアジャストの情報を表示しません)",
                      &mDoExt::HeapAdjustQuiet, 0x1);
}

void l_HIO::listenPropertyEvent(const JORPropertyEvent* property) {
    (void)property;
    JORMContext* mctx = attachJORMContext(8);
    JORReflexible::listenPropertyEvent(property);

    if ((u8*)property->id == &fopAcM::HeapDummyCreate) {
        if (fopAcM::HeapDummyCreate) {
            DummyCheckHeap_create();
        } else {
            DummyCheckHeap_destroy();
        }
    }

    releaseJORMContext(mctx);
}

void fopAcM_setWarningMessage_f(const fopAc_ac_c* i_actor, const char* i_filename, int i_line,
                                const char* i_msg, ...) {
    (void)i_msg;
    va_list args;
    va_start(args, i_msg);

    char buf[64];
    const char* name = dStage_getName(fopAcM_GetProfName(i_actor), i_actor->argument);
    snprintf(buf, sizeof(buf), "<%s> %s", name, i_msg);
    JUTAssertion::setWarningMessage_f_va(JUTAssertion::getSDevice(), i_filename, i_line, buf,
                                         args);  // Namespace issue

    va_end(args);
}

void fopAcM_showAssert_f(const fopAc_ac_c* i_actor, const char* i_filename, int i_line,
                                const char* i_msg, ...) {
    (void)i_msg;
    va_list args;
    va_start(args, i_msg);

    char buf[64];
    const char* name = dStage_getName(fopAcM_GetProfName(i_actor), i_actor->argument);
    snprintf(buf, sizeof(buf), "<%s> %s", name, i_msg);
    JUTAssertion::showAssert_f_va(JUTAssertion::getSDevice(), i_filename, i_line, buf,
                                  args);  // Namespace/Inlining issue
    OS_PANIC(267, "Halt");

    va_end(args);
}
#endif

fopAc_ac_c* fopAcM_FastCreate(s16 i_procName, FastCreateReqFunc i_createFunc, void* i_createData,
                              void* i_append) {
    return (fopAc_ac_c*)fpcM_FastCreate(i_procName, i_createFunc, i_createData, i_append);
}

void fopAcM_setStageLayer(void* i_proc) {
    scene_class* stageProc = fopScnM_SearchByID(dStage_roomControl_c::getProcID());
    JUT_ASSERT(367, stageProc != NULL);

    fpcM_ChangeLayerID(i_proc, fopScnM_LayerID(stageProc));
}

void fopAcM_setRoomLayer(void* i_proc, int i_roomNo) {
    if (i_roomNo >= 0) {
        scene_class* roomProc = fopScnM_SearchByID(dStage_roomControl_c::getStatusProcID(i_roomNo));
        JUT_ASSERT(390, roomProc != NULL);

        fpcM_ChangeLayerID(i_proc, fopScnM_LayerID(roomProc));
    }
}

s32 fopAcM_SearchByID(fpc_ProcID i_actorID, fopAc_ac_c** i_outActor) {
    if (fpcM_IsCreating(i_actorID)) {
        *i_outActor = NULL;
    } else {
        *i_outActor = (fopAc_ac_c*)fopAcIt_Judge((fopAcIt_JudgeFunc)fpcSch_JudgeByID, &i_actorID);
        if (*i_outActor == NULL) {
            return 0;
        }
    }
    return 1;
}

s32 fopAcM_SearchByName(s16 i_procName, fopAc_ac_c** i_outActor) {
    *i_outActor = (fopAc_ac_c*)fopAcIt_Judge((fopAcIt_JudgeFunc)fpcSch_JudgeForPName, &i_procName);
    if (*i_outActor == NULL) {
        return 0;
    } else {
        if (fpcM_IsCreating(fopAcM_GetID(*i_outActor))) {
            *i_outActor = NULL;
        }
        return 1;
    }
}

fopAcM_prm_class* fopAcM_CreateAppend() {
    fopAcM_prm_class* append = (fopAcM_prm_class*)cMl::memalignB(-4, sizeof(fopAcM_prm_class));
    if (append != NULL) {
        cLib_memSet(append, 0, sizeof(fopAcM_prm_class));
        append->base.setID = 0xFFFF;
        append->room_no = -1;
        append->scale.x = 10;
        append->scale.y = 10;
        append->scale.z = 10;
        append->parent_id = fpcM_ERROR_PROCESS_ID_e;
        append->argument = -1;
        IF_DUSK(append->mItemGiveOriginalNo = 0xFF;)
    }
    return append;
}

fopAcM_prm_class* createAppend(u16 i_setId, u32 i_parameters, const cXyz* i_pos, int i_roomNo,
    const csXyz* i_angle, const cXyz* i_scale, s8 i_argument,
    fpc_ProcID i_parentId IF_DUSK_ARG(u32 i_itemGiveTag) IF_DUSK_ARG(u8 i_itemOriginalNo)) {
    fopAcM_prm_class* append = fopAcM_CreateAppend();
    if (append == NULL) {
        return NULL;
    }

    append->base.setID = i_setId;
    IF_DUSK(append->mItemGiveTag = i_itemGiveTag;)
    IF_DUSK(append->mItemGiveOriginalNo = i_itemOriginalNo;)

    if (i_pos != NULL) {
        append->base.position = *i_pos;
    } else {
        append->base.position = cXyz::Zero;
    }

    append->room_no = i_roomNo;

    if (i_angle != NULL) {
        append->base.angle = *i_angle;
    } else {
        append->base.angle = csXyz::Zero;
    }

    if (i_scale != NULL) {
        append->scale.x = 10.0f * i_scale->x;
        append->scale.y = 10.0f * i_scale->y;
        append->scale.z = 10.0f * i_scale->z;
    } else {
        append->scale.x = 10;
        append->scale.y = 10;
        append->scale.z = 10;
    }

    append->base.parameters = i_parameters;
    append->parent_id = i_parentId;
    append->argument = i_argument;

    return append;
}

void fopAcM_Log(fopAc_ac_c const* i_actor, char const* i_message) {
    UNUSED(i_actor);
    UNUSED(i_message);
}

s32 fopAcM_delete(fopAc_ac_c* i_actor) {
    // "Deleting Actor"
    fopAcM_Log(i_actor, "アクターの削除");
    return fpcM_Delete(i_actor);
}

s32 fopAcM_delete(fpc_ProcID i_actorID) {
    void* actor = fopAcM_SearchByID(i_actorID);

    if (actor != NULL) {
        // "Deleting Actor"
        fopAcM_Log((fopAc_ac_c*)actor, "アクターの削除");
        return fpcM_Delete(actor);
    } else {
        return 1;
    }
}

fpc_ProcID fopAcM_create(s16 i_procName, u16 i_setId, u32 i_parameters, const cXyz* i_pos,
    int i_roomNo, const csXyz* i_angle, const cXyz* i_scale, s8 i_argument,
    createFunc i_createFunc IF_DUSK_ARG(u32 i_itemGiveTag) IF_DUSK_ARG(u8 i_itemOriginalNo)) {
    fopAcM_prm_class* append = createAppend(i_setId, i_parameters, i_pos, i_roomNo, i_angle,
        i_scale, i_argument, fpcM_ERROR_PROCESS_ID_e IF_DUSK_ARG(i_itemGiveTag)
            IF_DUSK_ARG(i_itemOriginalNo));
    if (append == NULL) {
        return fpcM_ERROR_PROCESS_ID_e;
    }

    return fpcM_Create(i_procName, i_createFunc, append);
}

fpc_ProcID fopAcM_create(s16 i_procName, u32 i_parameters, const cXyz* i_pos, int i_roomNo,
    const csXyz* i_angle, const cXyz* i_scale, s8 i_argument IF_DUSK_ARG(u32 i_itemGiveTag)
        IF_DUSK_ARG(u8 i_itemOriginalNo)) {
    return fopAcM_create(i_procName, 0xFFFF, i_parameters, i_pos, i_roomNo, i_angle, i_scale,
        i_argument, NULL IF_DUSK_ARG(i_itemGiveTag) IF_DUSK_ARG(i_itemOriginalNo));
}

fopAc_ac_c* fopAcM_fastCreate(s16 i_procName, u32 i_parameters, const cXyz* i_pos, int i_roomNo,
    const csXyz* i_angle, const cXyz* i_scale, s8 i_argument, createFunc i_createFunc,
    void* i_createFuncData IF_DUSK_ARG(u32 i_itemGiveTag) IF_DUSK_ARG(u8 i_itemOriginalNo)) {
    fopAcM_prm_class* append =
        createAppend(0xFFFF, i_parameters, i_pos, i_roomNo, i_angle, i_scale, i_argument,
            fpcM_ERROR_PROCESS_ID_e IF_DUSK_ARG(i_itemGiveTag) IF_DUSK_ARG(i_itemOriginalNo));
    if (append == NULL) {
        return NULL;
    }

    return (fopAc_ac_c*)fpcM_FastCreate(i_procName, i_createFunc, i_createFuncData, append);
}

fopAc_ac_c* fopAcM_fastCreate(const char* i_actorname, u32 i_parameters, const cXyz* i_pos,
                              int i_roomNo, const csXyz* i_angle, const cXyz* i_scale,
                              createFunc i_createFunc, void* i_createFuncData) {
    dStage_objectNameInf* nameInfo = dStage_searchName(i_actorname);
    if (nameInfo == NULL) {
        return NULL;
    }

    return fopAcM_fastCreate(nameInfo->procname, i_parameters, i_pos, i_roomNo, i_angle, i_scale,
                             nameInfo->argument, i_createFunc, i_createFuncData);
}

fpc_ProcID fopAcM_createChild(s16 i_procName, fpc_ProcID i_parentID, u32 i_parameters,
                              const cXyz* i_pos, int i_roomNo, const csXyz* i_angle,
                              const cXyz* i_scale, s8 i_argument, createFunc i_createFunc) {
    fopAcM_prm_class* append = createAppend(0xFFFF, i_parameters, i_pos, i_roomNo, i_angle, i_scale,
                                            i_argument, i_parentID);
    if (append == NULL) {
        return fpcM_ERROR_PROCESS_ID_e;
    }

    return fpcM_Create(i_procName, i_createFunc, append);
}

fpc_ProcID fopAcM_createChildFromOffset(s16 i_procName, fpc_ProcID i_parentID, u32 i_parameters,
                                        const cXyz* i_pos, int i_roomNo, const csXyz* i_angle,
                                        const cXyz* i_scale, s8 i_argument,
                                        createFunc i_createFunc) {
    fopAc_ac_c* parent_actor = fopAcM_SearchByID(i_parentID);
    s16 parent_angleY = parent_actor->current.angle.y;

    cXyz offset_pos;
    csXyz offset_angle;
    if (i_pos == NULL) {
        offset_pos = cXyz::Zero;
    } else {
        offset_pos = *i_pos;
    }

    if (i_angle == NULL) {
        offset_angle = csXyz::Zero;
    } else {
        offset_angle = *i_angle;
    }
    cXyz pos = parent_actor->current.pos;
    csXyz angle(offset_angle);

    angle.y += parent_angleY;
    pos.x += offset_pos.z * cM_ssin(parent_angleY) + offset_pos.x * cM_scos(parent_angleY);
    pos.y += offset_pos.y;
    pos.z += offset_pos.z * cM_scos(parent_angleY) - offset_pos.x * cM_ssin(parent_angleY);

    fopAcM_prm_class* append =
        createAppend(0xFFFF, i_parameters, &pos, i_roomNo, &angle, i_scale, i_argument, i_parentID);
    if (append == NULL) {
        return fpcM_ERROR_PROCESS_ID_e;
    }

    return fpcM_Create(i_procName, i_createFunc, append);
}

BOOL fopAcM_createHeap(fopAc_ac_c* i_this, u32 size, u32 align) {
    JUT_ASSERT(0, i_this);
    JUT_ASSERT(0, i_this->heap == NULL);

    // "Creating Actor Heap"
    fopAcM_Log(i_this, "アクターのヒープの生成");
    if (align == 0)
        align = 0x20;

    i_this->heap = mDoExt_createSolidHeapFromGameToCurrent(size, align);
    if (i_this->heap == NULL) {
        // "fopAcM_createHeap allocation failure\n"
        OSReport_Error("fopAcM_createHeap 確保失敗\n");
        JUT_CONFIRM(0, i_this->heap != NULL);
        return FALSE;
    }

    return TRUE;
}

void fopAcM_DeleteHeap(fopAc_ac_c* i_actor) {
    // "Destroying actor's heap"
    fopAcM_Log(i_actor, "アクターのヒープの破壊");
    if (i_actor->heap != NULL) {
        mDoExt_destroySolidHeap(i_actor->heap);
        i_actor->heap = NULL;
    }
}

s32 fopAcM_callCallback(fopAc_ac_c* i_actor, heapCallbackFunc i_callback, JKRHeap* i_heap) {
    JKRHeap* oldHeap = mDoExt_setCurrentHeap(i_heap);
    s32 ret = i_callback(i_actor);
    mDoExt_setCurrentHeap(oldHeap);
    return ret;
}

DUSK_GAME_DATA u8 fopAcM::HeapAdjustEntry;
DUSK_GAME_DATA u8 fopAcM::HeapAdjustUnk;
DUSK_GAME_DATA u8 fopAcM::HeapAdjustVerbose;
DUSK_GAME_DATA u8 fopAcM::HeapAdjustQuiet;
DUSK_GAME_DATA u8 fopAcM::HeapDummyCreate;
DUSK_GAME_DATA u8 fopAcM::HeapSkipMargin;
DUSK_GAME_DATA u8 fopAcM::HeapDummyCheck;
DUSK_GAME_DATA int fopAcM::HeapAdjustMargin =
#if VERSION == VERSION_SHIELD_DEBUG
    0x1000;
#else
    0x10000;
#endif

bool fopAcM_entrySolidHeap_(fopAc_ac_c* i_actor, heapCallbackFunc i_heapCallback, u32 i_size) {
#if DEBUG
    s16 procProfName = fopAcM_GetProfName(i_actor);

    char procNameString[16];
    fopAcM_getNameString(i_actor, procNameString);
#else
    const char* procNameString = fopAcM_getProcNameString(i_actor);
#endif
    JKRSolidHeap* heap = NULL;

    u32 adjustedHeap;
    bool result;

    if (DEBUG && fopAcM::HeapDummyCreate && !fopAcM::HeapDummyCheck && dch != NULL) {
        JKRHeap* dummy_heap = dch->getHeap();
        if (dummy_heap != NULL) {
            heap = mDoExt_createSolidHeap(-1, dummy_heap, 0x20);
            JUT_ASSERT(1211, heap);
            JKRHEAP_NAMEF(heap, "Actor mng (%s)", procNameString);

            if (fopAcM::HeapAdjustVerbose) {
                // Attempting registration with max dummy heap.
                OS_REPORT("ダミーヒープ最大で登録してみます。%08x\n", heap);
            }
            result = fopAcM_callCallback(i_actor, i_heapCallback, heap);
            if (!result) {
                // Registration failed with max dummy heap.
                OS_REPORT_ERROR("ダミーヒープ最大で登録失敗。%08x[%s]\n", heap->getFreeSize(),
                                procNameString);
            } else if (fopAcM::HeapAdjustVerbose) {
                // Registration successful with max dummy heap.
                OS_REPORT("ダミーヒープ最大で登録成功。\n");
            }

            mDoExt_destroySolidHeap(heap);
            heap = NULL;
            dch->setHeap(dummy_heap);
        }
    }

    if (fopAcM::HeapAdjustVerbose) {
        // fopAcM_entrySolidHeap Start [%s] Estimated Size=%08x
        OS_REPORT("\x1b[36mfopAcM_entrySolidHeap 開始 [%s] 見積もりサイズ=%08x\n\x1b[m",
                  procNameString, i_size);
    }

    if (i_size != 0) {
        i_size = ALIGN_NEXT(i_size, 0x10);
    }

    while (true) {
        if (i_size != 0) {
            if (fopAcM::HeapAdjustVerbose) {
                // Attempting to allocate with estimated heap size (%08x). [%s]
                OS_REPORT("見積もりヒープサイズで(%08x)確保してみます。 [%s]\n", i_size,
                          procNameString);
            }

            heap = mDoExt_createSolidHeapFromGame(i_size, 0x20);
            if (heap != NULL) {
                JKRHEAP_NAMEF(heap, "Actor mng (%s)", procNameString);
                if (fopAcM::HeapAdjustVerbose) {
                    // Attempting registration with estimated heap size. %08x [%s]
                    OS_REPORT("見積もりヒープサイズで登録してみます。%08x [%s]\n", heap,
                              procNameString);
                }

                result = fopAcM_callCallback(i_actor, i_heapCallback, heap);
                if (!result) {
                    if (!DEBUG || !fopAcM::HeapAdjustQuiet) {
                        // Registration failed with estimated heap size (%08x). %08x[%s]
                        OSReport_Error("見積もりヒープサイズ(%08x)で登録失敗しました。%08x[%s]\n",
                                        i_size, heap->getFreeSize(), procNameString);
                    }
                    mDoExt_destroySolidHeap(heap);
                    heap = NULL;
                }
#if !PLATFORM_GCN && VERSION != VERSION_WII_JPN
                else {
                    int margin = fopAcM::HeapAdjustMargin;
                    adjustedHeap = ALIGN_NEXT(heap->getHeapSize() - heap->getFreeSize(), 0x20);
#if PLATFORM_SHIELD
                    if (i_size < adjustedHeap + margin || fopAcM::HeapSkipMargin) {
#elif VERSION == VERSION_WII_USA_R2 || VERSION == VERSION_WII_PAL
                    if (i_size < adjustedHeap + margin || fopAcM::HeapAdjustUnk) {
#else
                    if (i_size < adjustedHeap + margin) {
#endif
                        if (!fopAcM::HeapAdjustEntry) {
                            u32 res = mDoExt_adjustSolidHeap(heap);
                            if (fopAcM::HeapAdjustVerbose) {
                                // Registration successful with estimated heap size. %08x %08x %08x
                                OS_REPORT(
                                    "見積もりヒープサイズで登録成功しました。 %08x %08x %08x\n",
                                    adjustedHeap, res, i_size);
                            }
                            i_actor->heap = heap;
                            return true;
                        }
                    } else {
                        if (!DEBUG || !fopAcM::HeapAdjustQuiet) {
                            // Too much free space remaining with estimated heap size. %08x %08x
                            // [%s]
                            OSReport_Warning(
                                "見積もりヒープサイズでは空きが多すぎます。 %08x %08x [%s]\n",
                                adjustedHeap, i_size, procNameString);
                        }
#if DEBUG
                        // Destroying heap temporarily to obtain exact size
                        OS_WARNING("正確なサイズを得るために一旦 heap を破棄します\n");
                        mDoExt_destroySolidHeap(heap);
                        heap = NULL;
#endif
                    }
                }
#endif
            } else {
                // Could not allocate estimated heap. %08x [%s]
                OSReport_Error("見積もりヒープが確保できませんでした。 %08x [%s]\n", i_size,
                                procNameString);
            }
        }

        if (heap == NULL) {
            heap = mDoExt_createSolidHeapFromGame(-1, 0x20);
            if (heap == NULL) {
                // Allocation failed with max free heap size. [%s]
                OSReport_Error("最大空きヒープサイズで確保失敗。[%s]\n", procNameString);
                return false;
            }
            JKRHEAP_NAMEF(heap, "Actor mng (%s)", procNameString);
#if DEBUG
            if (!fopAcM::HeapAdjustQuiet) {
                // Attempting registration with max heap size. %08x
                OS_REPORT("最大ヒープサイズで登録してみます。%08x\n", heap);
            }
            heap->alloc(16, 16);

            bool result2 = fopAcM_callCallback(i_actor, i_heapCallback, heap);

            if (!result2) {
                // Registration failed with max free heap size -16 (1st attempt).
                OS_REPORT_ERROR("最大空きヒープサイズ-16(1回目)で登録失敗。%08x[%s]\n",
                                heap->getFreeSize(), procNameString);
                mDoExt_destroySolidHeap(heap);
                heap = NULL;
                return false;
            }
            u32 prevAlignedHeapSize =
            ALIGN_PREV(heap->getHeapSize() - heap->getFreeSize() - 1, 0x10);
            heap->freeAll();
            
            bool result3 = fopAcM_callCallback(i_actor, i_heapCallback, heap);
            if (!result3) {
                // Registration failed with max free heap size (2nd attempt).
                OS_REPORT_ERROR("最大空きヒープサイズ(2回目)で登録失敗。%08x[%s]\n",
                                heap->getFreeSize(), procNameString);
                mDoExt_destroySolidHeap(heap);
                heap = NULL;
                return false;
            }

            u32 alignedHeapSize = ALIGN_NEXT(heap->getHeapSize() - heap->getFreeSize(), 0x10);

            if (prevAlignedHeapSize > alignedHeapSize + 0x20 ||
                prevAlignedHeapSize + 0x20 < alignedHeapSize)
            {
                // Sizes differ between 1st and 2nd attempts. Registration failed. [%s] 0x%08x
                // 0x%08x
                OS_REPORT_ERROR("1回目と2回目でサイズが違います。登録失敗。[%s] 0x%08x 0x%08x\n",
                                procNameString, prevAlignedHeapSize, alignedHeapSize);
                mDoExt_destroySolidHeap(heap);
                heap = NULL;
                return false;
            }

            if (!fopAcM::HeapAdjustQuiet) {
                u32 maxSize =
                    (prevAlignedHeapSize > alignedHeapSize) ? prevAlignedHeapSize : alignedHeapSize;

                if (!fopAcM::HeapAdjustQuiet) {
                    // Registration successful with max free heap size. [%s(%d)] 0x%08x 0x%08x
                    OS_WARNING("最大空きヒープサイズで登録成功。[%s(%d)] 0x%08x 0x%08x\n",
                               procNameString, procProfName, prevAlignedHeapSize, alignedHeapSize);
                }

                if (i_size == 0) {
                    if (!fopAcM::HeapAdjustQuiet) {
                        // Please set the estimated size value. (0x%08x)
                        OS_WARNING("見積もりサイズの値を設定してください。(0x%08x)\n", maxSize);
                    }
                } else if (i_size != maxSize) {
                    // Please change the estimated size value. (0x%08x -> 0x%08x) [%s]
                    OS_REPORT_ERROR("見積もりサイズの値を変更してください。(0x%08x→0x%08x) [%s]\n",
                                    i_size, maxSize, procNameString);
                } else if (fopAcM::HeapAdjustVerbose) {
                    // Matches the estimated size. (0x%08x)
                    OS_REPORT("見積もりサイズと一致しています。(0x%08x)\n", maxSize);
                }
            }
#else
            bool result2 = fopAcM_callCallback(i_actor, i_heapCallback, heap);
            if (!result2) {
                // "Entry failed for maximum heap size. %08x[%s]\n"
                OSReport_Error("最大空きヒープサイズで登録失敗。%08x[%s]\n", heap->getFreeSize(),
                               procNameString);
                mDoExt_destroySolidHeap(heap);
                return false;
            }
#endif
        }

        if (heap == NULL) {
            break;
        }

        if (!fopAcM::HeapAdjustEntry) {
            adjustedHeap = mDoExt_adjustSolidHeap(heap);
            if (fopAcM::HeapAdjustVerbose) {
                // Skipping exact size check for speed optimization. %08x
                OS_REPORT("高速化のためぴったりサイズは調べません。%08x\n", adjustedHeap);
            }
            i_actor->heap = heap;
            return true;
        } else {
            JKRSolidHeap* newHeap = NULL;
            u32 alignedSize = ALIGN_NEXT(heap->getHeapSize() - heap->getFreeSize(), 0x20);
            u32 adjOffset = 0x80;
            u32 freeSize = mDoExt_getGameHeap()->getFreeSize();

            if (alignedSize + adjOffset + 0x10 < freeSize) {
                newHeap = mDoExt_createSolidHeapFromGame(alignedSize, 0x20);
                JKRHEAP_NAMEF(newHeap, "Actor mng (%s)", procNameString);
            }

            if (fopAcM::HeapAdjustVerbose) {
                // Attempting registration with exact size. %08x %08x
                OS_REPORT("ぴったりサイズで登録してみます。%08x %08x\n", newHeap, alignedSize);
            }

            if (newHeap != NULL) {
                if (newHeap < heap) {
                    if (fopAcM::HeapAdjustVerbose) {
                        // Exact size heap was allocated at the front.
                        OS_REPORT("ぴったりサイズヒープは前のほうに確保されました。\n");
                    }
                    if (fopAcM::HeapAdjustVerbose) {
                        // Destroying the previous heap first. %08x
                        OS_REPORT("先にさっきのヒープは破壊しておきます。%08x\n", heap);
                    }

                    mDoExt_destroySolidHeap(heap);
                    heap = NULL;

                    result = fopAcM_callCallback(i_actor, i_heapCallback, newHeap);
                    JUT_ASSERT(1421, result != NULL);

                    if (!result) {
                        // Registration failed with exact size? (Bug)
                        OSReport_Error("ぴったりサイズで、登録失敗？(バグ)\n");
                        mDoExt_destroySolidHeap(newHeap);
                        newHeap = NULL;
                    } else if (fopAcM::HeapAdjustVerbose) {
                        // Registration successful with exact size.
                        OS_REPORT("ぴったりサイズで登録成功しました。\n");
                    }
                } else {
                    mDoExt_destroySolidHeap(newHeap);
                    newHeap = NULL;

                    if (fopAcM::HeapAdjustVerbose) {
                        // Exact size heap was allocated at the back, so it will not be used.
                        OS_REPORT(
                            "ぴったりサイズヒープは後ろのほうに確保されたので採用しません。\n");
                    }
                }
            } else if (fopAcM::HeapAdjustVerbose) {
                // Could not allocate new exact size heap.
                OS_REPORT("ぴったりサイズヒープを新たに確保できませんでした。\n");
            }

            if (newHeap != NULL) {
                adjustedHeap = mDoExt_adjustSolidHeap(newHeap);
                if (fopAcM::HeapAdjustVerbose) {
                    // Using the exact size heap. %08x
                    OS_REPORT("ぴったりサイズヒープを採用します。%08x\n", adjustedHeap);
                }
                i_actor->heap = newHeap;
                return true;
            }

            if (heap != NULL) {
                adjustedHeap = mDoExt_adjustSolidHeap(heap);
                if (fopAcM::HeapAdjustVerbose) {
                    // Using the previous heap. This is normal. %08x
                    OS_REPORT("さっきのヒープを採用します。これは正常です。%08x\n", adjustedHeap);
                }
                i_actor->heap = heap;
                return true;
            }

            OSReport_Error("ばぐばぐです\n");  // It is extremely buggy.
            JUT_ASSERT(1454, FALSE);
#if VERSION != VERSION_WII_USA_R0
            OSReport_Error("緊急回避措置\n");  // Emergency evasion measure.
            fopAcM::HeapAdjustEntry = false;
#endif
        }
    }
    // fopAcM_entrySolidHeap failed. [%s]
    OSReport_Error("fopAcM_entrySolidHeap だめでした [%s]\n", procNameString);
    return false;
}

bool fopAcM_entrySolidHeap(fopAc_ac_c* i_actor, heapCallbackFunc i_heapCallback, u32 i_size) {
    u8 var_r31 = fopAcM::HeapAdjustUnk;
    if (i_size & 0x80000000) {
        fopAcM::HeapAdjustUnk = true;
    }
#if DEBUG
    u8 var_r29 = fopAcM::HeapDummyCheck;
    if (i_size & 0x40000000) {
        fopAcM::HeapDummyCheck = true;
    };
#endif
u8 var_r30 = fopAcM::HeapAdjustEntry;
    if (i_size & 0x20000000) {
        fopAcM::HeapAdjustEntry = false;
    }
#if VERSION != VERSION_WII_USA_R0
    else if (i_size & 0x10000000) {
        fopAcM::HeapAdjustEntry = true;
    }
#endif

    u32 size = i_size & 0xFFFFFF;
#if TARGET_PC
    // bigger size increase to account for tphd large asset sizes
    if (dusk::tphd::is_enabled()) {
        size *= 8;
    } else {
        size *= 2;
    }
#endif
    bool result = fopAcM_entrySolidHeap_(i_actor, i_heapCallback, size);
#if DEBUG
    fopAcM::HeapDummyCheck = var_r29;
#endif
    fopAcM::HeapAdjustUnk = var_r31;
    fopAcM::HeapAdjustEntry = var_r30;

#if TARGET_PC
    if (result) {
        JKRHEAP_NAMEF(i_actor->heap, "Actor %d (%s)", i_actor->id, GetProcName(i_actor->profname));
    }
#endif

    return result;
}

void fopAcM_SetMin(fopAc_ac_c* i_actor, f32 i_minX, f32 i_minY, f32 i_minZ) {
    i_actor->cull.box.min.x = i_minX;
    i_actor->cull.box.min.y = i_minY;
    i_actor->cull.box.min.z = i_minZ;
}

void fopAcM_SetMax(fopAc_ac_c* i_actor, f32 i_maxX, f32 i_maxY, f32 i_maxZ) {
    i_actor->cull.box.max.x = i_maxX;
    i_actor->cull.box.max.y = i_maxY;
    i_actor->cull.box.max.z = i_maxZ;
}

void fopAcM_setCullSizeBox(fopAc_ac_c* i_actor, f32 i_minX, f32 i_minY, f32 i_minZ, f32 i_maxX,
                           f32 i_maxY, f32 i_maxZ) {
    i_actor->cull.box.min.x = i_minX;
    i_actor->cull.box.min.y = i_minY;
    i_actor->cull.box.min.z = i_minZ;

    i_actor->cull.box.max.x = i_maxX;
    i_actor->cull.box.max.y = i_maxY;
    i_actor->cull.box.max.z = i_maxZ;
}

void fopAcM_setCullSizeSphere(fopAc_ac_c* i_actor, f32 i_minX, f32 i_minY, f32 i_minZ, f32 radius) {
    i_actor->cull.sphere.center.x = i_minX;
    i_actor->cull.sphere.center.y = i_minY;
    i_actor->cull.sphere.center.z = i_minZ;
    i_actor->cull.sphere.radius = radius;
}

void fopAcM_setCullSizeBox2(fopAc_ac_c* i_actor, J3DModelData* i_modelData) {
    J3DJoint* jointNode = i_modelData->getJointNodePointer(0);
    fopAcM_setCullSizeBox(i_actor, 
                          i_actor->scale.x * jointNode->getMin()->x,
                          i_actor->scale.y * jointNode->getMin()->y,
                          i_actor->scale.z * jointNode->getMin()->z,
                          i_actor->scale.x * jointNode->getMax()->x,
                          i_actor->scale.y * jointNode->getMax()->y,
                          i_actor->scale.z * jointNode->getMax()->z);
}

bool fopAcM_addAngleY(fopAc_ac_c* i_actor, s16 i_target, s16 i_step) {
    csXyz* angle = fopAcM_GetAngle_p(i_actor);
    return cLib_chaseAngleS(&angle->y, i_target, i_step);
}

static void dummy(fopAc_ac_c* i_actor) {
    fopAcM_SetSpeedF(i_actor, 10.0f);
}

void fopAcM_calcSpeed(fopAc_ac_c* i_actor) {
    f32 xSpeed, ySpeed, zSpeed;
    f32 speedF = fopAcM_GetSpeedF(i_actor);
    f32 gravity = fopAcM_GetGravity(i_actor);
    cXyz* speed = fopAcM_GetSpeed_p(i_actor);

    xSpeed = speedF * cM_ssin(i_actor->current.angle.y);
    ySpeed = speed->y + gravity;
    zSpeed = speedF * cM_scos(i_actor->current.angle.y);

    if (ySpeed < fopAcM_GetMaxFallSpeed(i_actor)) {
        ySpeed = fopAcM_GetMaxFallSpeed(i_actor);
    }
    fopAcM_SetSpeed(i_actor, xSpeed, ySpeed, zSpeed);
}

void fopAcM_posMove(fopAc_ac_c* i_actor, const cXyz* i_movePos) {
    cXyz* pos = fopAcM_GetPosition_p(i_actor);
    cXyz* speed = fopAcM_GetSpeed_p(i_actor);
    pos->x += speed->x;
    pos->y += speed->y;
    pos->z += speed->z;

    if (i_movePos != NULL) {
        pos->x += i_movePos->x;
        pos->y += i_movePos->y;
        pos->z += i_movePos->z;
    }
}

void fopAcM_posMoveF(fopAc_ac_c* i_actor, const cXyz* i_movePos) {
    fopAcM_calcSpeed(i_actor);
    fopAcM_posMove(i_actor, i_movePos);
}

s16 fopAcM_searchActorAngleY(const fopAc_ac_c* i_actorA, const fopAc_ac_c* i_actorB) {
    return cLib_targetAngleY(fopAcM_GetPosition_p(i_actorA), fopAcM_GetPosition_p(i_actorB));
}

s16 fopAcM_searchActorAngleX(const fopAc_ac_c* i_actorA, const fopAc_ac_c* i_actorB) {
    const cXyz* posA = fopAcM_GetPosition_p(i_actorA);
    const cXyz* posB = fopAcM_GetPosition_p(i_actorB);

    f32 x_dist = posB->x - posA->x;
    f32 z_dist = posB->z - posA->z;
    f32 dist = JMAFastSqrt(x_dist * x_dist + z_dist * z_dist);
    return cM_atan2s(posB->y - posA->y, dist);
}

s32 fopAcM_seenActorAngleY(const fopAc_ac_c* i_actorA, const fopAc_ac_c* i_actorB) {
    s16 target_angle = cLib_targetAngleY(fopAcM_GetPosition_p(i_actorA), fopAcM_GetPosition_p(i_actorB));
    target_angle -= i_actorA->shape_angle.y;
    return abs(target_angle);
}

f32 fopAcM_searchActorDistance(const fopAc_ac_c* i_actorA, const fopAc_ac_c* i_actorB) {
    cXyz dist = (*fopAcM_GetPosition_p(i_actorB) - *fopAcM_GetPosition_p(i_actorA));
    return dist.abs();
}

f32 fopAcM_searchActorDistance2(const fopAc_ac_c* i_actorA, const fopAc_ac_c* i_actorB) {
    cXyz dist = (*fopAcM_GetPosition_p(i_actorB) - *fopAcM_GetPosition_p(i_actorA));
    return dist.abs2();
}

f32 fopAcM_searchActorDistanceXZ(const fopAc_ac_c* i_actorA, const fopAc_ac_c* i_actorB) {
    const cXyz* posA = fopAcM_GetPosition_p(i_actorA);
    const cXyz* posB = fopAcM_GetPosition_p(i_actorB);
    return (*posB - *posA).absXZ();
}

f32 fopAcM_searchActorDistanceXZ2(const fopAc_ac_c* i_actorA, const fopAc_ac_c* i_actorB) {
    const cXyz* posA = fopAcM_GetPosition_p(i_actorA);
    const cXyz* posB = fopAcM_GetPosition_p(i_actorB);
    return (*posB - *posA).abs2XZ();
}

BOOL fopAcM_rollPlayerCrash(fopAc_ac_c const* i_crashActor, f32 i_range, u32 i_flag, f32 i_max_y,
                            f32 i_min_y, BOOL param_5, f32 param_6) {
    daPy_py_c* player = (daPy_py_c*)dComIfGp_getPlayer(0);
    if (player != dComIfGp_getLinkPlayer()) {
        return FALSE;
    }

    f32 range = i_range + 40.0f;
    if (daPy_py_c::checkNowWolf()) {
        range += 55.0f;
    }

    f32 y_dist = fopAcM_searchPlayerDistanceY(i_crashActor);
    if (y_dist > i_min_y && y_dist < i_max_y &&
        (player->checkFrontRoll() || player->checkWolfDash()) &&
        fopAcM_searchPlayerDistanceXZ2(i_crashActor) < (range * range))
    {
        if (cM_scos(player->current.angle.y - fopAcM_searchPlayerAngleY(i_crashActor)) < param_6) {
            player->onFrollCrashFlg(i_flag, param_5);
            return TRUE;
        }
    }

    return FALSE;
}

bool fopAcM_checkCullingBox(Mtx m, f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2) {
    Vec tmp1 = {x1, y1, z1};
    Vec tmp2 = {x2, y2, z2};
    Mtx tmpMtx;
    cMtx_concat(j3dSys.getViewMtx(), m, tmpMtx);
    
    if (mDoLib_clipper::clip(tmpMtx, &tmp2, &tmp1))
        return true;
    else
        return false;
}

DUSK_GAME_DATA cull_box l_cullSizeBox[fopAc_CULLBOX_MAX_e] = {
    {
        {-40.0f, 0.0f, -40.0f},
        {40.0f, 125.0f, 40.0f},
    },
    {
        {-25.0f, 0.0f, -25.0f},
        {25.0f, 50.0f, 25.0f},
    },
    {
        {-50.0f, 0.0f, -50.0f},
        {50.0f, 100.0f, 50.0f},
    },
    {
        {-75.0f, 0.0f, -75.0f},
        {75.0f, 150.0f, 75.0f},
    },
    {
        {-100.0f, 0.0f, -100.0f},
        {100.0f, 800.0f, 100.0f},
    },
    {
        {-125.0f, 0.0f, -125.0f},
        {125.0f, 250.0f, 125.0f},
    },
    {
        {-150.0f, 0.0f, -150.0f},
        {150.0f, 300.0f, 150.0f},
    },
    {
        {-200.0f, 0.0f, -200.0f},
        {200.0f, 400.0f, 200.0f},
    },
    {
        {-600.0f, 0.0f, -600.0f},
        {600.0f, 900.0f, 600.0f},
    },
    {
        {-250.0f, 0.0f, -50.0f},
        {250.0f, 450.0f, 50.0f},
    },
    {
        {-60.0f, 0.0f, -20.0f},
        {40.0f, 130.0f, 150.0f},
    },
    {
        {-75.0f, 0.0f, -75.0f},
        {75.0f, 210.0f, 75.0f},
    },
    {
        {-70.0f, -100.0f, -80.0f},
        {70.0f, 240.0f, 100.0f},
    },
    {
        {-60.0f, -20.0f, -60.0f},
        {60.0f, 160.0f, 60.0f},
    },
#if DEBUG
    {
        {-200.0f, 0.0f, -200.0f},
        {200.0f, 400.0f, 200.0f},
    },
#endif
};

DUSK_GAME_DATA cull_sphere l_cullSizeSphere[fopAc_CULLSPHERE_MAX_e] = {
    {
        {0.0f, 0.0f, 0.0f},
        80.0f,
    },
    {
        {0.0f, 0.0f, 0.0f},
        50.0f,
    },
    {
        {0.0f, 0.0f, 0.0f},
        100.0f,
    },
    {
        {0.0f, 0.0f, 0.0f},
        150.0f,
    },
    {
        {0.0f, 0.0f, 0.0f},
        200.0f,
    },
    {
        {0.0f, 0.0f, 0.0f},
        250.0f,
    },
    {
        {0.0f, 0.0f, 0.0f},
        300.0f,
    },
    {
        {0.0f, 0.0f, 0.0f},
        400.0f,
    },
#if DEBUG
    {
        {0.0f, 0.0f, 0.0f},
        400.0f,
    },
#endif
};

s32 fopAcM_cullingCheck(fopAc_ac_c const* i_actor) {
    MtxP mtx_p;
#if AVOID_UB
    Mtx concat_mtx;
#endif

#if TARGET_PC
    if (dusk::getSettings().game.noActorDistanceCull) {
        return FALSE;
    }
#endif

    if (fopAcM_GetMtx(i_actor) == NULL) {
        mtx_p = j3dSys.getViewMtx();
    } else {
#if !AVOID_UB
        Mtx concat_mtx;
#endif
        cMtx_concat(j3dSys.getViewMtx(), fopAcM_GetMtx(i_actor), concat_mtx);
        mtx_p = concat_mtx;
    }

    f32 cullsize_far = fopAcM_getCullSizeFar(i_actor);
    if (dComIfGp_event_runCheck()) {
        cullsize_far *= dComIfGp_event_getCullRate();
    }

    if (fopAcM_CULLSIZE_IS_BOX(fopAcM_GetCullSize(i_actor))) {
        if (fopAcM_GetCullSize(i_actor) == fopAc_CULLBOX_CUSTOM_e) {
            if (fopAcM_getCullSizeFar(i_actor) > 0.0f) {
                mDoLib_clipper::changeFar(cullsize_far * mDoLib_clipper::getFar());
                u32 ret =
                    mDoLib_clipper::clip(mtx_p, &i_actor->cull.box.max, &i_actor->cull.box.min);
                mDoLib_clipper::resetFar();
                return ret;
            }

            return mDoLib_clipper::clip(mtx_p, &i_actor->cull.box.max, &i_actor->cull.box.min);
        }

        cull_box* box = &l_cullSizeBox[fopAcM_CULLSIZE_IDX(fopAcM_GetCullSize(i_actor))];

        if (fopAcM_getCullSizeFar(i_actor) > 0.0f) {
            mDoLib_clipper::changeFar(cullsize_far * mDoLib_clipper::getFar());
            u32 ret = mDoLib_clipper::clip(mtx_p, &box->max, &box->min);
            mDoLib_clipper::resetFar();
            return ret;
        }

        return mDoLib_clipper::clip(mtx_p, &box->max, &box->min);
    }

    if (fopAcM_GetCullSize(i_actor) == fopAc_CULLSPHERE_CUSTOM_e) {
        if (fopAcM_getCullSizeFar(i_actor) > 0.0f) {
            mDoLib_clipper::changeFar(cullsize_far * mDoLib_clipper::getFar());
            u32 ret = mDoLib_clipper::clip(mtx_p, fopAcM_getCullSizeSphereCenter(i_actor),
                                           fopAcM_getCullSizeSphereR(i_actor));
            mDoLib_clipper::resetFar();
            return ret;
        }

        return mDoLib_clipper::clip(mtx_p, fopAcM_getCullSizeSphereCenter(i_actor),
                                    fopAcM_getCullSizeSphereR(i_actor));
    }

    cull_sphere* sphere = &l_cullSizeSphere[fopAcM_CULLSIZE_Q_IDX(fopAcM_GetCullSize(i_actor))];

    if (fopAcM_getCullSizeFar(i_actor) > 0.0f) {
        mDoLib_clipper::changeFar(cullsize_far * mDoLib_clipper::getFar());
        u32 ret = mDoLib_clipper::clip(mtx_p, sphere->center, sphere->radius);
        mDoLib_clipper::resetFar();
        return ret;
    }

    return mDoLib_clipper::clip(mtx_p, sphere->center, sphere->radius);
}

void* event_second_actor(u16 i_flag) {
    (void)i_flag;
    return dComIfGp_getPlayer(0);
}

s32 fopAcM_orderTalkEvent(fopAc_ac_c* i_actorA, fopAc_ac_c* i_actorB, u16 i_priority, u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actorA)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 0x1FF;
    }

    return dComIfGp_event_order(dEvt_type_TALK_e, i_priority, i_flag, 0x14F, i_actorA, i_actorB, -1,
                                -1);
}

s32 fopAcM_orderTalkItemBtnEvent(u16 i_eventType, fopAc_ac_c* i_actorA, fopAc_ac_c* i_actorB,
                                 u16 i_priority, u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actorA)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 500;
    }

    return dComIfGp_event_order(i_eventType, i_priority, i_flag, 0x14F, i_actorA, i_actorB, -1, -1);
}

s32 fopAcM_orderSpeakEvent(fopAc_ac_c* i_actor, u16 i_priority, u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actor)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 0x1EA;
    }

    return dComIfGp_event_order(dEvt_type_TALK_e, i_priority, i_flag, 0x14F, dComIfGp_getPlayer(0),
                                i_actor, -1, -1);
}

s32 fopAcM_orderDoorEvent(fopAc_ac_c* i_actorA, fopAc_ac_c* i_actorB, u16 i_priority, u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actorA)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 0xFF;
    }

    s16 evid = i_actorB->eventInfo.getEventId();
    u8 toolid = i_actorB->eventInfo.getMapToolId();

    if (fopAcM_GetProfName(i_actorB) == fpcNm_Obj_Kshutter_e) {
        if (toolid != 0xFF) {
            evid = dComIfGp_getEventManager().getEventIdx(i_actorA, NULL, toolid);
        }
    } else if (fopAcM_GetProfName(i_actorB) == fpcNm_Obj_SmgDoor_e) {
    }
    OS_REPORT("toolid<%d>evid<%d>\n", toolid, evid);

    return dComIfGp_event_order(dEvt_type_DOOR_e, i_priority, i_flag, -1, i_actorA, i_actorB, evid,
                                toolid);
}

s32 fopAcM_orderCatchEvent(fopAc_ac_c* i_actorA, fopAc_ac_c* i_actorB, u16 i_priority, u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actorA)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 2;
    }

    return dComIfGp_event_order(dEvt_type_CATCH_e, i_priority, i_flag, -1, i_actorA, i_actorB, -1, -1);
}

s32 fopAcM_orderOtherEvent(fopAc_ac_c* i_actor, char const* i_eventName, u16 param_2, u16 i_flag,
                           u16 i_priority) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actor)))
    {
        return 0;
    }

    s16 eventIdx = dComIfGp_getEventManager().getEventIdx(i_actor, i_eventName, -1);
    if (eventIdx < 0) {
        return 0;
    }

    u16 eventPrio = dComIfGp_getEventManager().getEventPrio(i_actor, eventIdx);
    if (eventPrio == 0) {
        eventPrio = 0xFF;
    }

    if (i_priority != 0) {
        eventPrio = i_priority;
    }

    return dComIfGp_event_order(dEvt_type_OTHER_e, eventPrio, i_flag, param_2, i_actor,
                                event_second_actor(i_flag), eventIdx, -1);
}

s32 fopAcM_orderOtherEvent(fopAc_ac_c* i_actorA, fopAc_ac_c* i_actorB, char const* i_eventName,
                           u16 param_3, u16 i_flag, u16 i_priority) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actorA)))
    {
        return 0;
    }

    s16 eventIdx = dComIfGp_getEventManager().getEventIdx(i_actorA, i_eventName, -1);
    if (eventIdx < 0) {
        return 0;
    }

    u16 eventPrio = dComIfGp_getEventManager().getEventPrio(i_actorA, eventIdx);
    if (eventPrio == 0) {
        eventPrio = 0xFF;
    }

    if (i_priority != 0) {
        eventPrio = i_priority;
    }

    return dComIfGp_event_order(dEvt_type_OTHER_e, eventPrio, i_flag, param_3, i_actorA, i_actorB,
                                eventIdx, -1);
}

s32 fopAcM_orderChangeEventId(fopAc_ac_c* i_actor, s16 i_eventID, u16 i_flag, u16 param_3) {
    u16 eventPrio = dComIfGp_getEventManager().getEventPrio(i_actor, i_eventID);
    if (eventPrio == 0) {
        eventPrio = 0xFF;
    }

    return dComIfGp_event_order(dEvt_type_OTHER_e, eventPrio, i_flag | 0x400, param_3, i_actor,
                                event_second_actor(i_flag), i_eventID, -1);
}

s32 fopAcM_orderOtherEventId(fopAc_ac_c* i_actor, s16 i_eventID, u8 i_mapToolID, u16 param_3,
                             u16 i_priority, u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actor)))
    {
        return 0;
    }

    u16 newPriority = 50;
    u16 eventPrio;
    s32 roomNo = dComIfGp_roomControl_getStayNo();
    if (i_actor != NULL) {
        roomNo = fopAcM_GetRoomNo(i_actor);
    }

    if (i_priority != 0) {
        newPriority = i_priority;
    } else if (i_actor != NULL) {
        eventPrio = dComIfGp_getEventManager().getEventPrio(i_actor, i_eventID);

        if (eventPrio != 0) {
            newPriority = eventPrio;
        } else if (i_mapToolID != 0xFF) {
            dStage_MapEvent_dt_c* dt = dEvt_control_c::searchMapEventData(i_mapToolID, roomNo);

            if (dt != NULL) {
                newPriority = dt->priority;
            }
        }
    }

    return dComIfGp_event_order(dEvt_type_OTHER_e, newPriority, i_flag, param_3, i_actor,
                                event_second_actor(i_flag), i_eventID, i_mapToolID);
}

s32 fopAcM_orderMapToolEvent(fopAc_ac_c* i_actor, u8 param_1, s16 i_eventID, u16 param_3,
                             u16 i_flag, u16 param_5) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actor)))
    {
        return 0;
    }

    u16 newPriority = 100;
    s32 roomNo = dComIfGp_roomControl_getStayNo();
    if (i_actor != NULL) {
        roomNo = fopAcM_GetRoomNo(i_actor);
    }

    dStage_MapEvent_dt_c* dt = dEvt_control_c::searchMapEventData(param_1, roomNo);
    if (dt != NULL) {
        newPriority = dt->priority;
        
        if (i_eventID == 0xFF) {
            i_eventID = dComIfGp_getEventManager().getEventIdx(i_actor, param_1);
        }
    } else {
        OS_REPORT("\x1b[31m%s: %d: fopAcM_orderMapToolEvent() マップデータがみつかりません\n\x1b[m", __FILE__, 2984); // "Map data could not be found."
    }

    if (i_flag & 0x100) {
        newPriority = 3;
    }

    if (param_5 != 0) {
        newPriority = param_5;
    }

    return dComIfGp_event_order(dEvt_type_OTHER_e, newPriority, i_flag, param_3, i_actor,
                                event_second_actor(i_flag), i_eventID, param_1);
}

s32 fopAcM_orderMapToolAutoNextEvent(fopAc_ac_c* i_actor, u8 param_1, s16 i_eventID, u16 param_3,
                                     u16 i_flag, u16 param_5) {
    i_flag |= (u16)0x100;
    return fopAcM_orderMapToolEvent(i_actor, param_1, i_eventID, param_3, i_flag, param_5);
}

s32 fopAcM_orderPotentialEvent(fopAc_ac_c* i_actor, u16 i_flag, u16 param_2, u16 i_priority) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actor)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 0xFF;
    }

    return dComIfGp_event_order(dEvt_type_POTENTIAL_e, i_priority, i_flag, param_2, i_actor,
                                event_second_actor(i_flag), -1, -1);
}

s32 fopAcM_orderItemEvent(fopAc_ac_c* i_actor, u16 i_priority, u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actor)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 0xFF;
    }

    return dComIfGp_event_order(dEvt_type_ITEM_e, i_priority, i_flag, -1, dComIfGp_getPlayer(0),
                                i_actor, -1, -1);
}

s32 fopAcM_orderTreasureEvent(fopAc_ac_c* i_actorA, fopAc_ac_c* i_actorB, u16 i_priority,
                              u16 i_flag) {
    if (!dComIfGp_getEvent()->isOrderOK() &&
        (!(i_flag & 0x400) || !dComIfGp_getEvent()->isChangeOK(i_actorA)))
    {
        return 0;
    }

    if (i_priority == 0) {
        i_priority = 0xFF;
    }

    return dComIfGp_event_order(dEvt_type_TREASURE_e, i_priority, i_flag, -1, i_actorA, i_actorB, -1,
                                -1);
}

fopAc_ac_c* fopAcM_getTalkEventPartner(fopAc_ac_c const* i_this) {
    (void)i_this;
    return (fopAc_ac_c*)dComIfGp_event_getTalkPartner();
}

fopAc_ac_c* fopAcM_getItemEventPartner(fopAc_ac_c const* i_this) {
    (void)i_this;
    return (fopAc_ac_c*)dComIfGp_event_getItemPartner();
}

fopAc_ac_c* fopAcM_getEventPartner(fopAc_ac_c const* i_actor) {
    if (dComIfGp_event_getPt1() != i_actor) {
        return (fopAc_ac_c*)dComIfGp_event_getPt1();
    }

    return (fopAc_ac_c*)dComIfGp_event_getPt2();
}

fpc_ProcID fopAcM_createItemForPresentDemo(cXyz const* i_pos, int i_itemNo, u8 param_2,
    int i_itemBitNo, int i_roomNo, csXyz const* i_angle,
    cXyz const* i_scale IF_DUSK_ARG(u32 i_itemGiveTag)) {
    JUT_ASSERT(3214, 0 <= i_itemNo && i_itemNo < 256);
    dComIfGp_event_setGtItm(i_itemNo);

    if (i_itemNo == dItemNo_NONE_e) {
        OS_REPORT("プレゼントデモ用なのに「ハズレ」です！[%d]\n", i_itemNo); // Even though it is for a Present Demo, it is a 'Miss'!
        return fpcM_ERROR_PROCESS_ID_e;
    }

    return fopAcM_createDemoItem(i_pos, i_itemNo, i_itemBitNo, i_angle, i_roomNo, i_scale,
        param_2 IF_DUSK_ARG(i_itemGiveTag));
}

fpc_ProcID fopAcM_createItemForTrBoxDemo(cXyz const* i_pos, int i_itemNo, int i_itemBitNo,
    int i_roomNo, csXyz const* i_angle, cXyz const* i_scale IF_DUSK_ARG(u32 i_itemGiveTag)) {
    JUT_ASSERT(3259, 0 <= i_itemNo && i_itemNo < 256);
    dComIfGp_event_setGtItm(i_itemNo);

    if (i_itemNo == dItemNo_NONE_e) {
        OS_REPORT("ゲットデモ用なのに「ハズレ」です！[%d]\n", i_itemNo); // Even though it is for a Get Demo, it is a 'Miss'!
        return fpcM_ERROR_PROCESS_ID_e;
    }

    u8 param_7 = 0;
    return fopAcM_createDemoItem(i_pos, i_itemNo, i_itemBitNo, i_angle, i_roomNo, i_scale,
        param_7 IF_DUSK_ARG(i_itemGiveTag));
}

struct ItemTableList {
    /* 0x00 */ char mListName[11];
    /* 0x0B */ u8 mTableNum;
    /* 0x0C */ u8 padding[4];
    /* 0x10 */ u8 mTables[255][16];
};

u8 fopAcM_getItemNoFromTableNo(u8 i_tableNo) {
    u8 hp_max;
    u8 hp_percent;
    ItemTableList* tableList = (ItemTableList*)dComIfGp_getItemTable();
    
    if (i_tableNo == 255) {
        return i_tableNo;
    }
    
#if DEBUG
    u8 tableNum = tableList->mTableNum;
    if (tableNum - 1 < i_tableNo) {
        // "Table Num<%d>, Specified Table<%d>, over table num!\n"
        OSReport_Error("テーブル数<%d>、指定テーブル番号<%d>で、テーブル数オーバーしています！\n",
                       tableNum, i_tableNo);
        i_tableNo = 0;
    }
#endif

    hp_max = dComIfGs_getMaxLife() / 5 * 4;
    hp_percent = (dComIfGs_getLife() * 100) / hp_max;

    switch (i_tableNo) {
    case 150:
    case 160:
    case 170:
    case 180:
    case 190:
        if (hp_percent < 80) {
            if (hp_percent >= 60) {
                i_tableNo = i_tableNo + 1;
            } else if (hp_percent >= 40) {
                i_tableNo = i_tableNo + 2;
            } else if (hp_percent >= 20) {
                i_tableNo = i_tableNo + 3;
            } else {
                i_tableNo = i_tableNo + 4;
            }
        }
        break;
    }

    i_tableNo = tableList->mTables[i_tableNo][(int)cM_rndF(15.9999f)];
    return i_tableNo;
}

struct EnemyTableList {
    /* 0x0 */ u32 mTag;
    /* 0x4 */ int field_0x4;  // mTableNum?
    /* 0x8 */ u8 mData;
};

struct EnemyTable {
    /* 0x0 */ u8 mEnemyID;
    /* 0x1 */ u8 mItemTableNo;
    /* 0x2 */ char mStage[8];
};

fpc_ProcID fopAcM_createItemFromEnemyID(u8 i_enemyID, cXyz const* i_pos, int i_itemBitNo,
                                        int i_roomNo, csXyz const* i_angle, cXyz const* i_scale,
                                        f32* i_speedF, f32* i_speedY) {
    int itemNo;
    int tableNo = 0xFF;

#if TARGET_PC
    u8* data = (u8*)dEnemyItem_c::getItemData();
    data += 4;
    int tableNum = *(BE(int)*)data;
    data += 4;
#else
    u32* data = (u32*)dEnemyItem_c::getItemData();
    data++;
    int tableNum = (int)*data;
    data++;
#endif

    EnemyTable* table = (EnemyTable*)data;
    
    for (u32 i = 0; i < tableNum; i++) {
        if (i_enemyID == table->mEnemyID) {
            if (table->mStage[0] == '#') {
                tableNo = table->mItemTableNo;
            } else if (!strcmp(dComIfGp_getStartStageName(), table->mStage)) {
                tableNo = table->mItemTableNo;
                break;
            }
        }
        table++;
    }
    
    if (daPy_getPlayerActorClass()->checkHorseRide()) {
        tableNo = fopAcM_getItemNoFromTableNo(tableNo);
        void* actor =
            fopAcM_createItemForDirectGet(i_pos, tableNo, i_roomNo, NULL, NULL, 0.0f, 0.0f);
        return fopAcM_GetID(actor);
    }

    return fopAcM_createItemFromTable(i_pos, tableNo, i_itemBitNo, i_roomNo, i_angle, 0, i_scale,
                                      i_speedF, i_speedY, false);
}

fpc_ProcID fopAcM_createItemFromTable(cXyz const* i_pos, int i_itemNo, int i_itemBitNo,
                                      int i_roomNo, csXyz const* i_angle, int param_5,
                                      cXyz const* i_scale, f32* i_speedF, f32* i_speedY,
                                      bool i_createDirect) {
    // clang-format off
    JUT_ASSERT(3655, 0 <= i_itemNo && i_itemNo <= 255 && (-1 <= i_itemBitNo && i_itemBitNo < (dSv_info_c::DAN_ITEM + dSv_info_c::MEMORY_ITEM + dSv_info_c::ZONE_ITEM )) || i_itemBitNo == 255);
    // clang-format on

    u8 tableNum;
    ItemTableList* tableList;
    tableList = (ItemTableList*)dComIfGp_getItemTable();
    if (i_itemNo == 0xFF) {
        return fpcM_ERROR_PROCESS_ID_e;
    }

#if DEBUG
    tableNum = tableList->mTableNum;
    if (tableNum - 1 < i_itemNo) {
        OSReport_Error("テーブル数<%d>、指定テーブル番号<%d>で、テーブル数オーバーしています！\n",
                       tableNum, i_itemNo);
        i_itemNo = 0;
    }
#endif

    i_itemNo = fopAcM_getItemNoFromTableNo(i_itemNo);
    if (i_itemNo == dItemNo_NONE_e) {
        return fpcM_ERROR_PROCESS_ID_e;
    }

    void* create_actor;
    if (i_createDirect) {
        create_actor =
            fopAcM_createItemForDirectGet(i_pos, i_itemNo, i_roomNo, NULL, NULL, 0.0f, 0.0f);
    } else if (i_speedF == NULL && i_speedY == NULL) {
        create_actor = fopAcM_fastCreateItem2(i_pos, i_itemNo, i_itemBitNo, i_roomNo, param_5,
                                              i_angle, i_scale);
    } else {
        create_actor = fopAcM_fastCreateItem(i_pos, i_itemNo, i_roomNo, i_angle, i_scale, i_speedF,
                                             i_speedY, i_itemBitNo, param_5, NULL);
    }

    return fopAcM_GetID(create_actor);
}

fpc_ProcID fopAcM_createDemoItem(const cXyz* i_pos, int i_itemNo, int i_itemBitNo,
    const csXyz* i_angle, int i_roomNo, const cXyz* scale,
    u8 param_7 IF_DUSK_ARG(u32 i_itemGiveTag)) {
    // clang-format off
    JUT_ASSERT(3824, 0 <= i_itemNo && i_itemNo < 256 && (-1 <= i_itemBitNo && i_itemBitNo < (dSv_info_c::DAN_ITEM + dSv_info_c::MEMORY_ITEM + dSv_info_c::ZONE_ITEM )) || i_itemBitNo == 255);
    // clang-format on

    if (i_itemNo == dItemNo_NONE_e) {
        return fpcM_ERROR_PROCESS_ID_e;
    }

    u32 params = (i_itemNo & 0xFF) << 0x0 | (i_itemBitNo & 0x7F) << 0x8 | (param_7 & 0xFF) << 0x10;
    return fopAcM_create(
        fpcNm_Demo_Item_e, params, i_pos, i_roomNo, i_angle, scale, -1 IF_DUSK_ARG(i_itemGiveTag));
}

fpc_ProcID fopAcM_createItemForBoss(const cXyz* i_pos, int i_itemNo, int i_roomNo,
    const csXyz* i_angle, const cXyz* i_scale, f32 i_speedF, f32 i_speedY,
    int param_8 IF_DUSK_ARG(const char* i_itemCheckName)) {
    int _ = -1;
#if TARGET_PC
    const u8 originalItemNo = i_itemNo & 0xFF;
    // Overridden item checks do not set StageLife, so boss containers
    // also need a persistent local item bit.
    constexpr u8 kBossHeartContainerFlag = 0x9F;
    if (originalItemNo == dItemNo_UTAWA_HEART_e && param_8 == -1) {
        param_8 = kBossHeartContainerFlag;
    }
    u32 giveTag;
    if (i_itemCheckName != NULL) {
        i_itemNo = dusk::mods::item_check(i_itemCheckName, originalItemNo, NULL);
        giveTag = dusk::mods::item_give_tag(i_itemCheckName);
    } else {
        i_itemNo = dusk::mods::item_check_boss(originalItemNo, NULL);
        giveTag = dusk::mods::item_give_tag_boss();
    }

    if (i_itemNo == dItemNo_NONE_e) {
        const auto itemCheck = dusk::mods::item_check_commit(giveTag, originalItemNo, NULL);
        i_itemNo = itemCheck.itemNo;
        if (i_itemNo == dItemNo_NONE_e) {
            dusk::mods::item_check_complete(itemCheck, NULL);
            dComIfGs_onItem(param_8, i_roomNo);
            return fpcM_ERROR_PROCESS_ID_e;
        }
    }

    if (i_itemNo != originalItemNo) {
        const u32 params = 0xFFFF0000 | param_8 << 8 | (i_itemNo & 0xFF);
        dusk::mods::set_boss_item_actor_speeds(i_speedF, i_speedY);
        return fopAcM_create(fpcNm_Obj_LifeContainer_e, params, i_pos, i_roomNo, i_angle,
            i_scale, -1, giveTag, originalItemNo);
    }
#endif
    u32 params = 0xFFFF0000 | param_8 << 8 | (i_itemNo & 0xFF);

    fopAc_ac_c* actor = fopAcM_fastCreate(fpcNm_Obj_LifeContainer_e, params, i_pos, i_roomNo,
        i_angle, i_scale, -1, NULL, NULL IF_DUSK_ARG(giveTag) IF_DUSK_ARG(originalItemNo));
    if (actor != NULL) {
        actor->speedF = i_speedF;
        actor->speed.y = i_speedY;
    }

    return fopAcM_GetID(actor);
}

fpc_ProcID fopAcM_createItemForMidBoss(const cXyz* i_pos, int i_itemNo, int i_roomNo,
                                       const csXyz* i_angle, const cXyz* i_scale, int param_6,
                                       int param_7) {
    UNUSED(i_angle);
    UNUSED(param_6);
    fpc_ProcID ret = -1;
    csXyz angle(csXyz::Zero);
    ret = fopAcM_createItem(i_pos, i_itemNo, param_7, i_roomNo, &angle, i_scale, 0x6);
    return ret;
}

fopAc_ac_c* fopAcM_createItemForDirectGet(const cXyz* i_pos, int i_itemNo, int i_roomNo,
                                          const csXyz* i_angle, const cXyz* i_scale, f32 i_speedF,
                                          f32 i_speedY) {
    fopAc_ac_c* item = fopAcM_fastCreateItem(i_pos, i_itemNo, i_roomNo, i_angle, i_scale, &i_speedF, &i_speedY, -1,
                                 0x7, NULL);
    fopAc_ac_c* ret = item;
    return ret;
}

fopAc_ac_c* fopAcM_createItemForSimpleDemo(const cXyz* i_pos, int i_itemNo, int i_roomNo,
                                           const csXyz* i_angle, const cXyz* i_scale, f32 i_speedF,
                                           f32 i_speedY) {
    fopAc_ac_c* item = fopAcM_fastCreateItem(i_pos, i_itemNo, i_roomNo, i_angle, i_scale, &i_speedF, &i_speedY, -1,
                                 0x4, NULL);
    fopAc_ac_c* ret = item;
    return ret;
}

fpc_ProcID fopAcM_createItem(const cXyz* i_pos, int i_itemNo, int i_itemBitNo, int i_roomNo,
                             const csXyz* i_angle, const cXyz* i_scale, int param_7) {
    // clang-format off
    JUT_ASSERT(4067, 0 <= i_itemNo && i_itemNo < 256 && (-1 <= i_itemBitNo && i_itemBitNo < (dSv_info_c::DAN_ITEM + dSv_info_c::MEMORY_ITEM + dSv_info_c::ZONE_ITEM )) || i_itemBitNo == 255);
    // clang-format on

    if (i_itemNo == dItemNo_NONE_e) {
        return fpcM_ERROR_PROCESS_ID_e;
    }

    csXyz item_angle(csXyz::Zero);
    if (i_angle != NULL) {
        item_angle = *i_angle;
    } else {
        item_angle.y = cM_rndFX(0x7FFF);
    }
    item_angle.z = 0xFF;

    u8 item_no = check_itemno(i_itemNo);
    int unk = -1;
    fpc_ProcID ret;
    int i;
    
    u32 params = MAKE_ITEM_PARAMS(item_no, i_itemBitNo, unk, param_7);

    switch (i_itemNo) {
    case dItemNo_RECOVERY_FAILY_e:
        ret = fopAcM_create(fpcNm_Obj_Yousei_e, 0xFFFFFFFF, i_pos, i_roomNo, i_angle, i_scale, -1);
        break;
#if DEBUG
// Return pointer fopAc_ac_c* is uninitialized for these branches
    case dItemNo_SMALL_KEY_e:
        // "Small Key: Can't support map display, so program generation is prohibited!\n"
        OS_REPORT_ERROR("小さい鍵：マップ表示対応出来ないので、プログラム生成禁止！\n");
        JUT_ASSERT(4145, FALSE);
        break;
    case dItemNo_KANTERA_e:
        // "Lantern: Program generation is prohibited!\n"
        OS_REPORT_ERROR("カンテラ：プログラム生成禁止！\n");
        JUT_ASSERT(4149, FALSE);
        break;
    case dItemNo_LIGHT_DROP_e:
        // "Light Drop: Program generation is prohibited!\n"
        OS_REPORT_ERROR("光の雫：プログラム生成禁止！\n");
        JUT_ASSERT(4153, FALSE);
        break;
#endif
    case dItemNo_KAKERA_HEART_e:
    case dItemNo_UTAWA_HEART_e:
        ret = fopAcM_create(fpcNm_Obj_LifeContainer_e, params, i_pos, i_roomNo, i_angle, i_scale, -1);
        break;
    case dItemNo_TRIPLE_HEART_e:
        for (i = 0; i < 2; i++) {
            fopAcM_create(fpcNm_ITEM_e, params, i_pos, i_roomNo, &item_angle, i_scale, -1);
            item_angle.y = cM_rndFX(0x7FFF);
        }
    default:
        ret = fopAcM_create(fpcNm_ITEM_e, params, i_pos, i_roomNo, &item_angle, i_scale, -1);
        break;
    }

    return ret;
}

fopAc_ac_c* fopAcM_fastCreateItem2(const cXyz* i_pos, int i_itemNo, int i_itemBitNo, int i_roomNo,
                                   int param_5, const csXyz* i_angle, const cXyz* i_scale) {
    // clang-format off
    JUT_ASSERT(4202, 0 <= i_itemNo && i_itemNo < 256 && (-1 <= i_itemBitNo && i_itemBitNo < (dSv_info_c::DAN_ITEM + dSv_info_c::MEMORY_ITEM + dSv_info_c::ZONE_ITEM )) || i_itemBitNo == 255);
    // clang-format on

    csXyz item_angle(csXyz::Zero);

    if (i_itemNo == dItemNo_NONE_e) {
        return NULL;
    }

    if (i_angle != NULL) {
        item_angle = *i_angle;
    } else {
        item_angle.y = cM_rndFX(0x7FFF);
    }
    item_angle.z = 0xFF;

    u8 item_no = check_itemno(i_itemNo);
    int unk = -1;
    int i;
    fopAc_ac_c* ret;

    u32 params = MAKE_ITEM_PARAMS(item_no, i_itemBitNo, unk, param_5);

    switch (i_itemNo) {
    case dItemNo_RECOVERY_FAILY_e:
        ret = fopAcM_fastCreate(fpcNm_Obj_Yousei_e, 0xFFFFFFFF, i_pos, i_roomNo, i_angle, i_scale, -1,
                                NULL, NULL);
        break;
#if DEBUG
// Return pointer fopAc_ac_c* is uninitialized for these branches
    case dItemNo_SMALL_KEY_e:
        // "Small Key: Can't support map display, so program generation is prohibited!\n"
        OS_REPORT_ERROR("小さい鍵：マップ表示対応出来ないので、プログラム生成禁止！\n");
        JUT_ASSERT(4268, FALSE);
        break;
    case dItemNo_KANTERA_e:
        // "Lantern: Program generation is prohibited!\n"
        OS_REPORT_ERROR("カンテラ：プログラム生成禁止！\n");
        JUT_ASSERT(4272, FALSE);
        break;
    case dItemNo_LIGHT_DROP_e:
        // "Light Drop: Program generation is prohibited!\n"
        OS_REPORT_ERROR("光の雫：プログラム生成禁止！\n");
        JUT_ASSERT(4276, FALSE);
        break;
#endif
    case dItemNo_KAKERA_HEART_e:
    case dItemNo_UTAWA_HEART_e:
        ret = fopAcM_fastCreate(fpcNm_Obj_LifeContainer_e, params, i_pos, i_roomNo, i_angle, i_scale,
                                -1, NULL, NULL);
        break;
    case dItemNo_TRIPLE_HEART_e:
        for (i = 0; i < 2; i++) {
            ret = fopAcM_fastCreate(fpcNm_ITEM_e, params, i_pos, i_roomNo, &item_angle, i_scale, -1,
                                    NULL, NULL);
            item_angle.y = cM_rndFX(0x7FFF);
        }
    default:
        ret = fopAcM_fastCreate(fpcNm_ITEM_e, params, i_pos, i_roomNo, &item_angle, i_scale, -1, NULL,
                                NULL);
    }
    return ret;
}

fopAc_ac_c* fopAcM_fastCreateItem(const cXyz* i_pos, int i_itemNo, int i_roomNo,
                                  const csXyz* i_angle, const cXyz* i_scale, f32* i_speedF,
                                  f32* i_speedY, int i_itemBitNo, int param_9,
                                  createFunc i_createFunc) {
    JUT_ASSERT(4324, 0 <= i_itemNo && i_itemNo < 256);
    
    csXyz angle;
    if (i_itemNo == dItemNo_NONE_e) {
        return NULL;
    }

    u8 item_no = check_itemno(i_itemNo);
    u8 item_bit_no = (u8) i_itemBitNo;
    u8 last_param = (u8) param_9;
    
    int unk = -1;
    int i;
    fopAc_ac_c* ret;
    u32 params = MAKE_ITEM_PARAMS(item_no, item_bit_no, unk, last_param);
    
    if (i_speedF != NULL && isHeart(i_itemNo)) {
        *i_speedF = 2.0f * *i_speedF;
    }
    
    switch (i_itemNo) {
    case dItemNo_RECOVERY_FAILY_e:
        ret = fopAcM_fastCreate(fpcNm_Obj_Yousei_e, 0xFFFFFFFF, i_pos, i_roomNo, i_angle, i_scale, -1,
                                 NULL, NULL);
        break;
#if DEBUG
// Return pointer fopAc_ac_c* is uninitialized for these branches
    case dItemNo_SMALL_KEY_e:
        // "Small Key: Can't support map display, so program generation is prohibited!\n"
        OS_REPORT_ERROR("小さい鍵：マップ表示対応出来ないので、プログラム生成禁止！\n");
        JUT_ASSERT(4383, FALSE);
        break;
    case dItemNo_KANTERA_e:
        // "Lantern: Program generation is prohibited!\n"
        OS_REPORT_ERROR("カンテラ：プログラム生成禁止！\n");
        JUT_ASSERT(4387, FALSE);
        break;
    case dItemNo_LIGHT_DROP_e:
        // "Light Drop: Program generation is prohibited!\n"
        OS_REPORT_ERROR("光の雫：プログラム生成禁止！\n");
        JUT_ASSERT(4391, FALSE);
        break;
#endif
    case dItemNo_KAKERA_HEART_e:
    case dItemNo_UTAWA_HEART_e:
        ret = fopAcM_fastCreate(fpcNm_Obj_LifeContainer_e, params, i_pos, i_roomNo, i_angle, i_scale,
                                 -1, NULL, NULL);
        break;
    case dItemNo_TRIPLE_HEART_e:
        for (i = 0; i < 2; i++) {
            if (i_angle != NULL) {
                angle = *i_angle;
            } else {
                angle = csXyz::Zero;
            }
            angle.z = 0xFF;
            ANGLE_ADD(angle.y, cM_rndFX(0x2000));

            ret = (fopAc_ac_c*)fopAcM_fastCreate(
                fpcNm_ITEM_e, params, i_pos, i_roomNo, &angle, i_scale, -1, i_createFunc, NULL);

            if (ret != NULL) {
                if (i_speedF != NULL) {
                    ret->speedF = *i_speedF * (1.0f + cM_rndFX(0.3f));
                }

                if (i_speedY != NULL) {
                    ret->speed.y = *i_speedY * (1.0f + cM_rndFX(0.2f));
                }
            }
        }
    default:
        if (i_angle != NULL) {
            angle = *i_angle;
        } else {
            angle = csXyz::Zero;
        }
        angle.z = 0xFF;

        ret = fopAcM_fastCreate(fpcNm_ITEM_e, params, i_pos, i_roomNo,
                                                           &angle, i_scale, -1, i_createFunc, NULL);

        if (ret != NULL) {
            if (i_speedF != NULL) {
                ret->speedF = *i_speedF;
            }

            if (i_speedY != NULL) {
                ret->speed.y = *i_speedY;
            }
        }
    }

    return ret;
}

void dummySetAll() {
    cXyz().setall(0.0f);
}

fpc_ProcID fopAcM_createBokkuri(u16 i_setId, const cXyz* i_pos, int i_itemNo, int i_itemBit,
                                int i_roomNo, const cXyz* param_6, int i_itemType, int param_8) {
    u32 params = 0;
    csXyz params_ex(0, 0, 0);
    if (param_6 != NULL) {
        params_ex.y = param_6->atan2sX_Z();
        ANGLE_ADD(params_ex.y, (f32)0x800 * cM_rndFX(1.0f));
        param_8 = 1;
    }

    daObjCarry_c::make_prm_bokkuri(&params, &params_ex, i_itemNo, i_itemBit, i_itemType, param_8);
    return fopAcM_create(fpcNm_Obj_Carry_e, i_setId, params, i_pos, i_roomNo, &params_ex, NULL, -1, NULL);
}

fpc_ProcID fopAcM_createWarpHole(const cXyz* i_pos, const csXyz* i_angle, int i_roomNo, u8 param_4,
                                 u8 param_5, u8 param_6) {
    if (param_6 == 0xFF) {
        param_6 = param_4;
    }
    u32 actorParams = 0x17000000 + 0xFF;
    u32 actorParamsOut =  actorParams | (param_5 << 0x1B) | (param_6 << 0x10) | (param_4 << 0x8);
    return fopAcM_create(fpcNm_Obj_BossWarp_e, actorParamsOut, i_pos, i_roomNo, i_angle, NULL, -1);
}

void* enemySearchJugge(void* i_actor, void* i_data) {
    if (i_actor != NULL && fopAcM_IsActor(i_actor) && fopAcM_GetGroup((fopAc_ac_c*)i_actor) == fopAc_ENEMY_e)
    {
        return i_actor;
    } else {
        return NULL;
    }
    UNUSED(i_data);
}

fopAc_ac_c* fopAcM_myRoomSearchEnemy(s8 roomNo) {
    JUT_ASSERT(4659, roomNo >= 0);

    scene_class* roomProc = fopScnM_SearchByID(dStage_roomControl_c::getStatusProcID(roomNo));
    JUT_ASSERT(4662, roomProc != NULL);

    {
        daPy_py_c* player = (daPy_py_c*)dComIfGp_getPlayer(0);
        fopAc_ac_c* actor = fopAcM_SearchByID(player->getGrabActorID());

        if (actor != NULL && fopAcM_GetGroup(actor) == 2) {
            return actor;
        }
    }

    return (fopAc_ac_c*)fpcM_JudgeInLayer(fpcM_LayerID(roomProc), enemySearchJugge, NULL);
}

void dummyStatusCheck(int i_roomNo, u8 i_flag) {
    dComIfGp_roomControl_checkStatusFlag(i_roomNo, i_flag);
}

void fopAcM_DrawCullingBox(const fopAc_ac_c* i_actor, const GXColor& i_color) {
    if (fopAcM_CULLSIZE_IS_BOX(fopAcM_GetCullSize(i_actor))) {
        cXyz vertices[8];

        cXyz* min;
        cXyz* max;

        if (fopAcM_GetCullSize(i_actor) == fopAc_CULLBOX_CUSTOM_e) {
            min = (cXyz*)&i_actor->cull.box.min;
            max = (cXyz*)&i_actor->cull.box.max;
        } else {
            cull_box* box = &l_cullSizeBox[fopAcM_CULLSIZE_IDX(fopAcM_GetCullSize(i_actor))];
            min = (cXyz*)&box->min;
            max = (cXyz*)&box->max;
        }

        vertices[0].set(min->x, max->y, min->z);
        vertices[1].set(max->x, max->y, min->z);
        vertices[2].set(min->x, max->y, max->z);
        vertices[3].set(max->x, max->y, max->z);
        vertices[4].set(min->x, min->y, min->z);
        vertices[5].set(max->x, min->y, min->z);
        vertices[6].set(min->x, min->y, max->z);
        vertices[7].set(max->x, min->y, max->z);

        if (fopAcM_GetMtx(i_actor) != NULL) {
            cMtx_multVecArray(fopAcM_GetMtx(i_actor), vertices, vertices, 8);
        }

        dDbVw_drawCube8pXlu(vertices, i_color);
    } else {
        cXyz center;
        f32 radius;

        if (fopAcM_GetCullSize(i_actor) == fopAc_CULLSPHERE_CUSTOM_e) {
            radius = fopAcM_getCullSizeSphereR(i_actor);
            if (fopAcM_GetMtx(i_actor) != NULL) {
                cMtx_multVec(fopAcM_GetMtx(i_actor), &i_actor->cull.sphere.center, &center);
            } else {
                center = fopAcM_getCullSizeSphereCenter(i_actor);
            }
        } else {
            radius = l_cullSizeSphere[fopAcM_CULLSIZE_Q_IDX(fopAcM_GetCullSize(i_actor))].radius;
            if (fopAcM_GetMtx(i_actor) != NULL) {
                cMtx_multVec(
                    fopAcM_GetMtx(i_actor),
                    &l_cullSizeSphere[fopAcM_CULLSIZE_Q_IDX(fopAcM_GetCullSize(i_actor))].center,
                    &center);
            } else {
                center =
                    l_cullSizeSphere[fopAcM_CULLSIZE_Q_IDX(fopAcM_GetCullSize(i_actor))].center;
            }
        }

        dDbVw_drawSphereXlu(center, radius, i_color, 1);
    }
}

fpc_ProcID fopAcM_createDisappear(const fopAc_ac_c* i_actor, const cXyz* i_pos, u8 i_size,
                                  u8 i_type, u8 i_enemyID) {
    u32 param = (i_enemyID << 0x10) | (i_size << 0x8) | i_type;
    fopAc_ac_c* actor = fopAcM_fastCreate(
        fpcNm_DISAPPEAR_e, param, i_pos, fopAcM_GetRoomNo(i_actor), &i_actor->current.angle, NULL, 0xFF,
        NULL, NULL);
    return fopAcM_GetID(actor);
}

void fopAcM_setCarryNow(fopAc_ac_c* i_actor, int param_1) {
    i_actor->actor_status |= fopAcStts_CARRY_NOW_e;

    if (param_1 != 0) {
        fopAcM_setStageLayer(i_actor);
        fopAcM_onActor(i_actor);
    }
}

void fopAcM_cancelCarryNow(fopAc_ac_c* i_actor) {
    if (fopAcM_checkCarryNow(i_actor)) {
        i_actor->actor_status &= ~fopAcStts_CARRY_NOW_e;

        if (fopAcM_GetHomeRoomNo(i_actor) != -1 &&
            fopScnM_SearchByID(dStage_roomControl_c::getStatusProcID(fopAcM_GetRoomNo(i_actor))) !=
                NULL)
        {
            fopAcM_setRoomLayer(i_actor, fopAcM_GetRoomNo(i_actor));
        }

        i_actor->shape_angle.z = 0;
        i_actor->shape_angle.x = 0;

        if (dComIfGp_event_runCheck() && fopAcM_GetGroup(i_actor) != fopAc_ENEMY_e) {
            i_actor->actor_status |= fopAcStts_STAFF_EXTRA_e;
        }
    }
}

BOOL fopAcM_otoCheck(fopAc_ac_c const* i_actor, f32 param_1) {
    SND_INFLUENCE* sound = dKy_Sound_get();

    if (sound->actor_id != fpcM_ERROR_PROCESS_ID_e && fopAcM_GetID(i_actor) != sound->actor_id) {
        cXyz tmp = sound->position - i_actor->current.pos;

        if (tmp.abs() < param_1) {
            return sound->field_0xc;
        }
    }

    return FALSE;
}

BOOL fopAcM_otherBgCheck(fopAc_ac_c const* param_0, fopAc_ac_c const* param_1) {
    dBgS_LinChk linChk;
    cXyz _;
    cXyz start;
    cXyz end;

    end = param_1->current.pos;
    end.y += 100.0f;

    start = param_0->current.pos;
    start.y = param_0->eyePos.y;

    linChk.Set(&start, &end, param_0);

    if (dComIfG_Bgsp().LineCross(&linChk)) {
        return TRUE;
    }

    return FALSE;
}

BOOL fopAcM_wayBgCheck(fopAc_ac_c const* param_0, f32 param_1, f32 param_2) {
    dBgS_LinChk linChk;
    cXyz offset;
    cXyz start;
    cXyz end;

    start = param_0->current.pos;
    start.y += param_2;
    cMtx_YrotS((MtxP)calc_mtx, param_0->shape_angle.y);

    offset.x = 0.0f;
    offset.y = 50.0f;
    offset.z = param_1;

    MtxPosition(&offset, &end);
    end += param_0->current.pos;

    linChk.Set(&start, &end, param_0);

    if (dComIfG_Bgsp().LineCross(&linChk)) {
        return TRUE;
    }

    return FALSE;
}

BOOL fopAcM_plAngleCheck(fopAc_ac_c const* i_actor, s16 i_angle) {
    fopAc_ac_c* player = dComIfGp_getPlayer(0);
    s16 angle = i_actor->shape_angle.y - player->shape_angle.y;
    if (angle <= i_angle && angle >= (s16)-i_angle) {
        return FALSE;
    }

    return TRUE;
}

static l_HIO l_hio;

static fopAcM_lc_c l_actorLC;

// stripped function
void fopAcM_GetRealMin(const fopAc_ac_c*) {
    static cXyz min;
}

// stripped function
void fopAcM_GetRealMax(const fopAc_ac_c*) {
    static cXyz max;
}

DUSK_GAME_DATA dBgS_ObjLinChk fopAcM_lc_c::mLineCheck;

DUSK_GAME_DATA dBgS_ObjGndChk fopAcM_gc_c::mGndCheck;

DUSK_GAME_DATA f32 fopAcM_gc_c::mGroundY;

void fopAcM_effSmokeSet1(u32* param_0, u32* param_1, cXyz const* param_2, csXyz const* param_3,
                         f32 param_4, dKy_tevstr_c const* param_5, int param_6) {
    cXyz p2(param_2->x, param_2->y + 100.0f, param_2->z);
    if (fopAcM_gc_c::gndCheck(&p2)) {
        p2.y = fopAcM_gc_c::getGroundY() + TREG_F(7);
        cXyz stack_18(param_4, param_4, param_4);
        *param_0 =
            dComIfGp_particle_setSimpleFoot(*param_0, param_1, *fopAcM_gc_c::getGroundCheck(), &p2,
                                            param_5, param_6, param_3, &stack_18, NULL, 0xff, NULL);
    }
}

void fopAcM_effHamonSet(u32* param_0, cXyz const* param_1, f32 param_2, f32 emitRate) {
    cXyz tmp(param_2, param_2, param_2);
    static u16 const hamon_name[2] = {0x01B2, 0x01B3};

    for (int i = 0; i < 2; i++) {
        *param_0 = dComIfGp_particle_set(*param_0, hamon_name[i], param_1, NULL, &tmp);

        JPABaseEmitter* emitter = dComIfGp_particle_getEmitter(*param_0);
        if (emitter != NULL) {
            emitter->setRate(emitRate);
        }
        param_0++;
    }
}

s32 fopAcM_riverStream(cXyz* param_0, s16* param_1, f32* param_2, f32 param_3) {
    (void)&param_0;
    (void)&param_1;
    (void)&param_2;
    (void)&param_3;

    return 0;
}

s32 fopAcM_carryOffRevise(fopAc_ac_c* param_0) {
    fopAc_ac_c* player = dComIfGp_getPlayer(0);
    dBgS_LinChk linChk;
    cXyz offset;
    cXyz start;
    cXyz end;

    start = player->current.pos;
    start.y = param_0->current.pos.y;
    cMtx_YrotS((MtxP)calc_mtx, player->shape_angle.y);

    offset.x = 0.0f;
    offset.y = param_0->current.pos.y - player->current.pos.y;
    offset.z = 150.0f + AREG_F(17);

    MtxPosition(&offset, &end);
    end += player->current.pos;

    linChk.Set(&start, &end, param_0);

    if (dComIfG_Bgsp().LineCross(&linChk)) {
        param_0->current.pos.x = player->current.pos.x;
        param_0->current.pos.z = player->current.pos.z;
        param_0->old.pos = param_0->current.pos;
        param_0->speedF = 0.0f;
        return 1;
    }

    return 0;
}

static void vectle_calc(const DOUBLE_POS* pDpos, cXyz* pOut) {
    f64 len = sqrt(pDpos->x * pDpos->x + pDpos->y * pDpos->y + pDpos->z * pDpos->z);
    if (len != 0.0) {
        pOut->x = pDpos->x / len;
        pOut->y = pDpos->y / len;
        pOut->z = pDpos->z / len;
    } else {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
        pOut->z = 0.0f;
    }
}

static void get_vectle_calc(const cXyz* pXyzA, const cXyz* pXyzB, cXyz* pOut) {
    DOUBLE_POS dPos;
    dPos.x = pXyzB->x - pXyzA->x;
    dPos.y = pXyzB->y - pXyzA->y;
    dPos.z = pXyzB->z - pXyzA->z;
    vectle_calc(&dPos, pOut);
}

// Wii: NONMATCHING, regalloc r30/r31
void fopAcM_setEffectMtx(const fopAc_ac_c* i_actor, const J3DModelData* modelData) {
    const cXyz* pEyePos = &i_actor->eyePos;
    camera_class* camera = dCam_getCamera();
    cXyz v1 = *pEyePos - camera->view.lookat.eye;
    cXyz v2;
    get_vectle_calc(&i_actor->tevStr.field_0x32c, pEyePos, &v2);
    cXyz half;
    C_VECHalfAngle(&v1, &v2, &half);
    Mtx mtx;
    C_MTXLookAt(mtx, &cXyz::Zero, &cXyz::BaseY, &half);
    f32 scale = 1.0f + IREG_F(0);
    mDoMtx_stack_c::scaleS(scale, scale, 1.0); //
    static Mtx const mtx_adj = {
        {0.5f, 0.0f, 0.0f, 0.5f},
        {0.0f, -0.5f, 0.0f, 0.5f},
        {0.0f, 0.0f, 1.0f, 0.0f},
    };
    mDoMtx_stack_c::concat(mtx_adj);
    mDoMtx_stack_c::concat(mtx);
    mDoMtx_stack_c::get()[0][3] = 0.0;
    mDoMtx_stack_c::get()[1][3] = 0.0;
    mDoMtx_stack_c::get()[2][3] = 0.0;

    Mtx mtx2;
    cMtx_copy(mDoMtx_stack_c::get(), mtx2);
    for (u16 i = 0; i < modelData->getMaterialNum(); i++) {
        J3DMaterial* material = modelData->getMaterialNodePointer(i);
        for (u32 j = 0; j < 8; j++) {
            J3DTexMtx* texMtx = material->getTexMtx(j);
            if (texMtx != NULL) {
                J3DTexMtxInfo* info = &texMtx->getTexMtxInfo();
                switch (info->mInfo) {
                case 6:
                    texMtx->setEffectMtx(mtx2);
                    break;
                }
            }
        }
    }
}

const char* fopAcM_getProcNameString(const fopAc_ac_c* i_actor) {
    s16 prof_name = fopAcM_GetProfName(i_actor);
    const char* name = dStage_getName2(prof_name, i_actor->argument);
    return name != NULL ? name : "UNKOWN";
}

static const fopAc_ac_c* fopAcM_findObjectCB(fopAc_ac_c const* i_actor, void* i_data) {
    if (!fopAcM_IsExecuting(fopAcM_GetID(i_actor))) {
        return NULL;
    }

    fopAcM_search_prm* prm = (fopAcM_search_prm*)i_data;

    if (prm->procname == fopAcM_GetProfName(i_actor) && prm->argument == i_actor->argument) {
        if (prm->prm0 == 0 || prm->prm1 == (prm->prm0 & fopAcM_GetParam(i_actor))) {
            return i_actor;
        }
    }

    return NULL;
}

fopAc_ac_c* fopAcM_searchFromName(char const* name, u32 param0, u32 param1) {
    fopAcM_search_prm prm;
    prm.prm0 = param0;
    prm.prm1 = param1;

    dStage_objectNameInf* objInf = dStage_searchName(name);
    if (objInf == NULL) {
        return NULL;
    }

    prm.procname = objInf->procname;
    prm.argument = objInf->argument;
    return fopAcM_Search((fopAcIt_JudgeFunc)fopAcM_findObjectCB, &prm);
}

fopAc_ac_c* fopAcM_findObject4EventCB(fopAc_ac_c* i_actor, void* i_data) {
    if (i_data == NULL || !fopAcM_IsExecuting(fopAcM_GetID(i_actor))) {
        return NULL;
    }

    fopAcM_search4ev_prm* prm = (fopAcM_search4ev_prm*)i_data;

    if (prm->procname == fopAcM_GetProfName(i_actor) && prm->argument == i_actor->argument) {
        if (prm->event_id < 0 || prm->event_id == i_actor->eventInfo.getIdx()) {
            return i_actor;
        }
    }

    return NULL;
}

fopAc_ac_c* fopAcM_searchFromName4Event(char const* i_name, s16 i_eventID) {
    fopAcM_search4ev_prm prm;
    prm.event_id = i_eventID;
    SAFE_STRCPY(prm.name, i_name);

    char* chr = std::strchr(prm.name, ':');
    if (chr != NULL) {
        chr[0] = 0;
        chr++;
        prm.event_id = 0;

        for (; *chr != 0; chr++) {
            if (*chr < '0' || *chr > '9') {
                prm.event_id = 0xFFFF;
                break;
            }
            prm.event_id = prm.event_id * 10 + (chr[0] - 0x30);
        }
    }

    dStage_objectNameInf* objInf = dStage_searchName(prm.name);
    if (objInf == NULL) {
        return 0;
    }

    prm.procname = objInf->procname;
    prm.argument = objInf->argument;
    return fopAcM_Search((fopAcIt_JudgeFunc)fopAcM_findObject4EventCB, &prm);
}

DUSK_GAME_DATA dBgS_ObjRoofChk fopAcM_rc_c::mRoofCheck;

DUSK_GAME_DATA dBgS_WtrChk fopAcM_wt_c::mWaterCheck;

DUSK_GAME_DATA f32 fopAcM_rc_c::mRoofY;

DUSK_GAME_DATA f32 fopAcM_wt_c::mWaterY;

s32 fopAcM_getWaterY(cXyz const* param_0, f32* o_waterY) {
    if (fopAcM_wt_c::waterCheck(param_0) && fopAcM_wt_c::getPolyAtt0() != 6) {
        *o_waterY = fopAcM_wt_c::getWaterY();
        return 1;
    } else {
        *o_waterY = -G_CM3D_F_INF;
        return 0;
    }
}

void fpoAcM_relativePos(fopAc_ac_c const* i_actor, cXyz const* i_pos, cXyz* o_pos) {
    s16 angle = -i_actor->shape_angle.y;
    cXyz pos;
    pos = *i_pos - i_actor->current.pos;

    o_pos->x = (pos.z * cM_ssin(angle)) + (pos.x * cM_scos(angle));
    o_pos->y = pos.y;
    o_pos->z = (pos.z * cM_scos(angle)) - (pos.x * cM_ssin(angle));
}

s32 fopAcM_getWaterStream(cXyz const* pos, cBgS_PolyInfo const& polyinfo, cXyz* speed,
                          int* power, BOOL param_4) {
    if (daTagStream_c::getTop() != NULL) {
        for (daTagStream_c* stream = daTagStream_c::getTop(); stream != NULL; stream = stream->getNext()) {
            if (stream->checkStreamOn() && (!param_4 || stream->checkCanoeOn()) &&
                stream->checkArea(pos))
            {
                *speed = stream->speed;
                *power = stream->getPower();
                return 1;
            }
        }
    }

    if (param_4) {
        return 0;
    }

    if (dComIfG_Bgsp().ChkPolySafe(polyinfo)) {
        if (dPath_GetPolyRoomPathVec(polyinfo, speed, power) != 0) {
            speed->normalizeZP();
            return 1;
        }
    } else {
        *speed = cXyz::Zero;
        *power = 0;
    }

    return 0;
}

s16 fopAcM_getPolygonAngle(cBgS_PolyInfo const& poly, s16 param_1) {
    if (!dComIfG_Bgsp().ChkPolySafe(poly)) {
        return 0;
    }

    cM3dGPla plane;
    if (!dComIfG_Bgsp().GetTriPla(poly, &plane)) {
        return 0;
    }

    return fopAcM_getPolygonAngle(&plane, param_1);
}

s16 fopAcM_getPolygonAngle(cM3dGPla const* p_plane, s16 param_1) {
    if (p_plane == NULL) {
#if DEBUG
        JUT_ASSERT(5810, FALSE);
#else
        return 0;
#endif
    }

    f32 cos = cM_scos(p_plane->mNormal.atan2sX_Z() - param_1);
    f32 xz = JMAFastSqrt(SQUARE(p_plane->mNormal.x) + SQUARE(p_plane->mNormal.z));
    xz *= cos;
    return cM_atan2s(xz, p_plane->mNormal.y);
}

bool fopAcM_lc_c::lineCheck(cXyz const* i_start, cXyz const* i_end, fopAc_ac_c const* i_actor) {
    mLineCheck.Set(i_start, i_end, i_actor);
    return dComIfG_Bgsp().LineCross(&mLineCheck);
}

bool fopAcM_lc_c::dummyCheck(cM3dGPla* i_plane) {
    return getTriPla(i_plane);
}

bool fopAcM_gc_c::gndCheck(cXyz const* i_pos) {
    mGndCheck.SetPos(i_pos);
    mGroundY = (f32)dComIfG_Bgsp().GroundCross(&mGndCheck);
    return -G_CM3D_F_INF != mGroundY;
}

bool fopAcM_rc_c::roofCheck(cXyz const* i_pos) {
    mRoofCheck.SetPos(*i_pos);
    mRoofY = dComIfG_Bgsp().RoofChk(&mRoofCheck);
    return G_CM3D_F_INF != mRoofY;
}

bool fopAcM_wt_c::waterCheck(cXyz const* i_pos) {
    cXyz pos(i_pos->x, i_pos->y - 500.0f, i_pos->z);
    mWaterCheck.Set(pos, i_pos->y + 500.0f);

    if (dComIfG_Bgsp().WaterChk(&mWaterCheck)) {
        mWaterY = mWaterCheck.GetHeight();
        return true;
    }

    return false;
}

BOOL fopAcM_getNameString(const fopAc_ac_c* i_actor, TEXT_SPAN o_name) {
    SAFE_STRCPY(o_name, dStage_getName(fopAcM_GetProfName(i_actor), i_actor->argument));
    return TRUE;
}

void fopAcM_initManager() {
#if DEBUG
    DummyCheckHeap_init();
    if (fopAcM::HeapDummyCreate != 0) {
        DummyCheckHeap_create();
    }
    l_hio.entry();
#endif
}
