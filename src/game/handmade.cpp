#include "game/handmade.h"
#include "game/handmade_game.h"

// Moved back to the original unity build style with no .h declaration and .cpp impl seperation
// That caused more headaches than actually helping development

//#include "game/handmade_intrinsics.cpp"
//#include "game/math/handmade_math.cpp"

//#include "game/handmade_memory.cpp"

//#include "game/handmade_random.cpp"

//#include "game/handmade_intrinsics.cpp"
//#include "game/handmade_memory.cpp"
//#include "game/handmade_random.cpp"
//#include "game/handmade_sim_region.cpp"
//#include "game/handmade_world.cpp"
//#include "game/math/handmade_math.cpp"

/// Original unity build

// Any global variables need to be initialized after hot reload (so probably every frame)
GLOBAL ThreadContext* gThreadContext;
//GLOBAL GameMemory* gMemory;
GLOBAL GameMemory* gDebugMemory;

// clang-format off
// NOTE: just a hacky way to print things from game code
// TODO: think of a better way!
// TODO: relies on gnu extension on clang, not perfect but will suffice
//#define PRINT(format, ...) (*gMemory->exports.DEBUGPrint)(gThreadContext, format, ##__VA_ARGS__)
#define PRINT(format, ...) (*gDebugMemory->exports.DEBUGPrint)(gThreadContext, format, ##__VA_ARGS__)
// clang-format on

// clang-format off
#include "game/handmade_world.cpp"
#include "game/handmade_sim_region.cpp"
#include "game/handmade_entity.cpp"
#include "game/handmade_render_group.cpp"
// clang-format on

/**
 * Write the sound data to buff
 */
INTERNAL void
OutputSound(const GameState* gameState, const SoundOutputBuffer* buff) {
    UNUSED_PARAMS(gameState, buff);
}

NODISCARD
INTERNAL inline Vec2
TopDownAlign(LoadedBitmapInfo* bitmap, Vec2 align) {
    ASSERT(bitmap);
    align.y = static_cast<f32>(bitmap->height - 1) - align.y;
    align.x = SafeRatio0(align.x, static_cast<f32>(bitmap->width));
    align.y = SafeRatio0(align.y, static_cast<f32>(bitmap->height));

    return align;
}

INTERNAL void
SetTopDownAlign(HeroBitmaps* heroBitmaps, Vec2 align) {
    align = TopDownAlign(&heroBitmaps->head, align);

    heroBitmaps->head.alignPercentage = align;
    heroBitmaps->cape.alignPercentage = align;
    heroBitmaps->torso.alignPercentage = align;
}

// Struct packing to avoid manual work
#pragma pack(push, 1)

// https://en.wikipedia.org/wiki/BMP_file_format#Example_2
struct BitmapHeader {
    u16 type;
    u32 fileSize;
    i16 reserved1;
    i16 reserved2;
    u32 bitMapOffset;
    u32 size;
    i32 width;
    i32 height;
    u16 planes;
    u16 bitsPerPixel;
    u32 compression;
    u32 sizeOfBitmap;
    i32 horzResolution;
    i32 vertResolution;
    u32 colorsUsed;
    u32 colorsImportant;

    u32 redMask;
    u32 greenMask;
    u32 blueMask;
    //u32 alphaMask;
};

#pragma pack(pop)

NODISCARD
INTERNAL LoadedBitmapInfo
DEBUGLoadBMP(ThreadContext* threadContext, debug_read_file* readFile, const char* filename,
             Vec2 align) {
    LoadedBitmapInfo result{};

    auto readFileResult{ readFile(threadContext, filename) };
    if (readFileResult.content) {
        const BitmapHeader* bitMapHeader{ static_cast<BitmapHeader*>(readFileResult.content) };
        u32* pixels{ reinterpret_cast<u32*>(static_cast<u8*>(readFileResult.content) +
                                            bitMapHeader->bitMapOffset) };

        result.memory = pixels;
        result.width = bitMapHeader->width;
        result.height = bitMapHeader->height;
        result.alignPercentage = TopDownAlign(&result, align); // Y is top-down aligned
        result.widthOverHeight =
            SafeRatio0(static_cast<f32>(result.width), static_cast<f32>(result.height));

        // IMPORTANT: Byte order of bmp is determined by the header!
        // It seems we have a value of 3 for compression always, and the masks change between files!
        // NOTE: can most likely support other compression values as well!
        ASSERT(bitMapHeader->compression == 3);
        ASSERT(bitMapHeader->height >= 0);

        const u32 redMask{ bitMapHeader->redMask };
        const u32 greenMask{ bitMapHeader->greenMask };
        const u32 blueMask{ bitMapHeader->blueMask };
        const u32 alphaMask{ ~(redMask | greenMask | blueMask) };
        //const u32 alphaMask{ bitMapHeader->alphaMask }; commented out to investigate crash reason

        // Can also use _rotl
        // https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/rotl-rotl64-rotr-rotr64?view=msvc-170
        const auto redShift{ FindLeastSignificantBitSet(redMask) };
        const auto greenShift{ FindLeastSignificantBitSet(greenMask) };
        const auto blueShift{ FindLeastSignificantBitSet(blueMask) };
        const auto alphaShift{ FindLeastSignificantBitSet(alphaMask) };

        ASSERT(redShift.found);
        ASSERT(greenShift.found);
        ASSERT(blueShift.found);
        ASSERT(alphaShift.found);

        const i32 redShiftDown{ static_cast<i32>(redShift.index) };
        const i32 greenShiftDown{ static_cast<i32>(greenShift.index) };
        const i32 blueShiftDown{ static_cast<i32>(blueShift.index) };
        const i32 alphaShiftDown{ static_cast<i32>(alphaShift.index) };

        u32* srcDest{ pixels };
        for (i32 y{}; y < bitMapHeader->height; ++y) {
            for (i32 x{}; x < bitMapHeader->width; ++x) {
                // TODO: web build crashes here due to:
                // A bit weird as we changed nothing here and it worked earlier

                // clang-format off
                /*
                ../../src\game/handmade.cpp:153:32: runtime error: load of misaligned address
                0x064726a2 for type 'u32 *' (aka 'unsigned int *'),
                which requires 4 byte alignment <anonymous code>:1:145535
                0x064726a2: note: pointer points here <anonymous code>:1:145535
                00 00  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  00 00 00 00 00 00 <anonymous code>:1:145535
                             ^ <anonymous code>:1:145535
                Aborted(alignment fault) <anonymous code>:1:145535
                Uncaught RuntimeError: Aborted(alignment fault)
                */
                // clang-format on

                const u32 color{ *srcDest };

                Vec4 texel{ static_cast<f32>((color & redMask) >> redShiftDown),
                            static_cast<f32>((color & greenMask) >> greenShiftDown),
                            static_cast<f32>((color & blueMask) >> blueShiftDown),
                            static_cast<f32>((color & alphaMask) >> alphaShiftDown) };

                // @Speed
                // TODO: this is now much slower and slows startup A LOT!
                texel = SRGB255ToLinear1(texel);

// Premultiplied alpha
#if 0
// Old way
               const f32 an{ a / 255.0f };
                r = r * an;
                g = g * an;
                b = b * an;
#else
                texel.rgb *= texel.a;
#endif
                texel = Linear1ToSRGB255(texel);

// TODO: episode 52, use rotateleft and right?
#if 0
                *srcDest++ = ((((color >> alphaShift.index) & 0xFF) << 24) |
                              (((color >> redShift.index) & 0xFF) << 16) |
                              (((color >> greenShift.index) & 0xFF) << 8) |
                              (((color >> blueShift.index) & 0xFF) << 0));
#else
                *srcDest++ = ((static_cast<u32>(texel.a + 0.5f) << 24) |
                              (static_cast<u32>(texel.r + 0.5f) << 16) |
                              (static_cast<u32>(texel.g + 0.5f) << 8) |
                              (static_cast<u32>(texel.b + 0.5f) << 0));
#endif
            }
        }
    } else {
        PRINT("Couldn't load bmp: %s\n", filename);
    }

    result.pitch = result.width * bitmap_Bytes_Per_Pixel;

#if 0
    result.pitch = -result.width * bitmap_Bytes_Per_Pixel;
    result.memory = static_cast<u8*>(result.memory) - (result.pitch * (result.height - 1));
#endif

    return result;
}

NODISCARD
INTERNAL LoadedBitmapInfo
DEBUGLoadBMP(ThreadContext* threadContext, debug_read_file* readFile, const char* filename) {
    auto bmp{ DEBUGLoadBMP(threadContext, readFile, filename, Vec2{}) };
    bmp.alignPercentage = Vec2{ 0.5f, 0.5f };
    return bmp;
}

// @Remove
NODISCARD
INTERNAL WorldPosition
ChunkPositionFromTilePosition(World* world, i32 tileX, i32 tileY, i32 tileZ,
                              Vec3 additionalOffset = {}) {
    const f32 tileSideInMeters{ 1.4f };
    const f32 tileDepthInMeters{ 3.0f };

    const Vec3 tileDim{ tileSideInMeters, tileSideInMeters, tileDepthInMeters };
    const Vec3 offset{ tileDim * Vec3{ tileX, tileY, tileZ } };
    WorldPosition basePos{};
    const WorldPosition result{ MapIntoChunkSpace(world, basePos, offset + additionalOffset) };
    ASSERT(IsCanonical(world, result.offset_));

    return result;
}

struct AddLowEntityResult {
    LowEntity* lowEntity;
    i32 lowIndex;
};

/**
 * Adds an entity to the low entity array
 */
//NODISCARD
INTERNAL AddLowEntityResult
AddLowEntity(GameState* gameState, EntityType type, WorldPosition pos) {
    ASSERT(gameState->lowEntityCount < gameState->lowEntities.size);

    const i32 entityIndex{ gameState->lowEntityCount++ };
    auto* lowEntity{ &gameState->lowEntities[entityIndex] };

    // TODO: No need to clear maybe
    *lowEntity = LowEntity{};
    lowEntity->sim.type = type;
    lowEntity->sim.collision = gameState->nullCollision;
    lowEntity->startingPos = pos;
    lowEntity->pos = NullWorldPos();

    ChangeEntityLocation(gameState->world, &gameState->worldArena, entityIndex, lowEntity, &pos);

    AddLowEntityResult result{ lowEntity, entityIndex };

    return result;
}

NODISCARD
INTERNAL AddLowEntityResult
AddGroundedEntity(GameState* gameState, EntityType type, WorldPosition pos,
                  SimEntityCollisionVolumeGroup* collision) {
    auto entity{ AddLowEntity(gameState, type, pos) };
    entity.lowEntity->sim.collision = collision;
    return entity;
}

INTERNAL void
InitHitpoints(LowEntity* lowEntity, i32 hitPointCount) {
    ASSERT(hitPointCount < lowEntity->sim.hitPoints.size);
    lowEntity->sim.hitPointMax = hitPointCount;

    for (i32 i{}; i < lowEntity->sim.hitPointMax; ++i) {
        HitPoint* hitPoint{ &lowEntity->sim.hitPoints[i] };
        //hitPoint->flags = 0;
        hitPoint->filledAmount = hit_Point_Sub_Count;
    }
}

NODISCARD
INTERNAL AddLowEntityResult
AddSword(GameState* gameState) {
    auto sword{ AddLowEntity(gameState, EntityType::SWORD, NullWorldPos()) };
    auto* lowEntity{ sword.lowEntity };

    PRINT("New sword: %d\n", sword.lowIndex);

    lowEntity->sim.collision = gameState->swordCollision;
    // TODO: needed?
    AddFlags(&lowEntity->sim, SimEntityFlags::NON_SPATIAL | SimEntityFlags::MOVEABLE);

    return sword;
}

NODISCARD
INTERNAL AddLowEntityResult
AddPlayer(GameState* gameState) {
    const auto pos{ gameState->cameraPos };
    const auto player{ AddGroundedEntity(gameState, EntityType::HERO, pos,
                                         gameState->heroCollision) };
    auto* lowEntity{ player.lowEntity };
    PRINT("New player: %d\n", player.lowIndex);

    AddFlags(&lowEntity->sim, SimEntityFlags::COLLIDES | SimEntityFlags::MOVEABLE);

    InitHitpoints(lowEntity, 3);

    auto sword{ AddSword(gameState) };
    lowEntity->sim.sword.index = sword.lowIndex;

    // We add the rule every time the sword is used
    //AddCollisionRule(gameState, player.lowIndex, sword.lowIndex, false);

    // Not needed for now
    //EntityToHighFreq(gameState, entityIndex);

    // Camera to follow first player
    if (!gameState->cameraFollowingEntityIndex) {
        gameState->cameraFollowingEntityIndex = player.lowIndex;
    }

    return player;
}

//NODISCARD
INTERNAL AddLowEntityResult
AddStair(GameState* gameState, i32 tileX, i32 tileY, i32 tileZ) {
    auto pos{ ChunkPositionFromTilePosition(gameState->world, tileX, tileY, tileZ) };
    auto stair{ AddGroundedEntity(gameState, EntityType::STAIRWELL, pos,
                                  gameState->stairwellCollision) };
    auto* lowEntity{ stair.lowEntity };

    AddFlags(&lowEntity->sim, SimEntityFlags::COLLIDES);
    lowEntity->sim.walkableDim = lowEntity->sim.collision->totalVolume.dim.xy;
    lowEntity->sim.walkableHeight = gameState->typicalFloorHeight;

    return stair;
}

//NODISCARD
INTERNAL AddLowEntityResult
AddWall(GameState* gameState, i32 tileX, i32 tileY, i32 tileZ) {
    auto pos{ ChunkPositionFromTilePosition(gameState->world, tileX, tileY, tileZ) };
    auto wall{ AddGroundedEntity(gameState, EntityType::WALL, pos, gameState->wallCollision) };
    auto* lowEntity{ wall.lowEntity };

    AddFlags(&lowEntity->sim, SimEntityFlags::COLLIDES);

    return wall;
}

//NODISCARD
INTERNAL AddLowEntityResult
AddMonster(GameState* gameState, i32 tileX, i32 tileY, i32 tileZ) {
    auto pos{ ChunkPositionFromTilePosition(gameState->world, tileX, tileY, tileZ) };
    auto monster{ AddGroundedEntity(gameState, EntityType::MONSTER, pos,
                                    gameState->monsterCollision) };

    auto* lowEntity{ monster.lowEntity };
    AddFlags(&lowEntity->sim, SimEntityFlags::COLLIDES | SimEntityFlags::MOVEABLE);

    InitHitpoints(lowEntity, 5);

    return monster;
}

//NODISCARD
INTERNAL AddLowEntityResult
AddFamiliar(GameState* gameState, i32 tileX, i32 tileY, i32 tileZ) {
    auto pos{ ChunkPositionFromTilePosition(gameState->world, tileX, tileY, tileZ) };
    auto familiar{ AddGroundedEntity(gameState, EntityType::FAMILIAR, pos,
                                     gameState->familiarCollision) };

    auto* lowEntity{ familiar.lowEntity };
    AddFlags(&lowEntity->sim, SimEntityFlags::COLLIDES | SimEntityFlags::MOVEABLE);

    // TODO: change to true when we get the stop follow to work
    lowEntity->sim.followingHero = false;

    return familiar;
}

NODISCARD
INTERNAL SimEntityCollisionVolumeGroup*
MakeSimpleCollision(GameState* gameState, f32 dimX, f32 dimY, f32 dimZ) {
    auto* collision{ PushStruct(&gameState->worldArena, SimEntityCollisionVolumeGroup) };
    collision->volumeCount = 1;
    collision->volumes = PushArray(&gameState->worldArena, 1, SimEntityCollisionVolume);
    collision->totalVolume.dim = Vec3{ dimX, dimY, dimZ };
    collision->totalVolume.offsetPos = Vec3{ 0, 0, 0.5f * dimZ };
    collision->volumes[0] = collision->totalVolume;

    return collision;
}

NODISCARD
INTERNAL SimEntityCollisionVolumeGroup*
MakeNullCollision(GameState* gameState) {
    auto* collision{ PushStruct(&gameState->worldArena, SimEntityCollisionVolumeGroup) };
    collision->volumeCount = 0;
    collision->volumes = nullptr;
    collision->totalVolume.offsetPos = {};
    // Negative?
    collision->totalVolume.dim = {};
    return collision;
}

INTERNAL AddLowEntityResult
AddStandardRoom(GameState* gameState, i32 absTileX, i32 absTileY, i32 absTileZ) {
    auto pos{ ChunkPositionFromTilePosition(gameState->world, absTileX, absTileY, absTileZ) };
    auto entity{ AddGroundedEntity(gameState, EntityType::SPACE, pos,
                                   gameState->standardRoomCollision) };
    AddFlags(&entity.lowEntity->sim, SimEntityFlags::TRAVERSABLE);

    return entity;
}

INTERNAL void
ClearBitmap(LoadedBitmapInfo* bitmap) {
    if (bitmap->memory) {
        ZeroMem(bitmap, bitmap->width * bitmap->height * bitmap_Bytes_Per_Pixel);
    }
}

NODISCARD
INTERNAL LoadedBitmapInfo
MakeEmptyBitmap(MemoryArena* arena, i32 width, i32 height, bool32 clearToZero = true) {
    LoadedBitmapInfo result{};

    result.width = width;
    result.height = height;
    result.pitch = width * bitmap_Bytes_Per_Pixel;
    const i32 totalSize{ width * height * bitmap_Bytes_Per_Pixel };
    result.memory = PushSize(arena, totalSize);
    if (clearToZero) {
        ClearBitmap(&result);
    }

    return result;
}

INTERNAL void
MakeSphereNormalMap(LoadedBitmapInfo* bitmap, f32 roughness) {
    const f32 invWidth{ 1.0f / (bitmap->width - 1) };
    const f32 invHeight{ 1.0f / (bitmap->height - 1) };

    u8* row{ static_cast<u8*>(bitmap->memory) };
    for (i32 y{}; y < bitmap->height; ++y) {
        u32* pixel{ reinterpret_cast<u32*>(row) };
        for (i32 x{}; x < bitmap->width; ++x) {
            const Vec2 bitmapUV{ invWidth * static_cast<f32>(x), invHeight * static_cast<f32>(y) };

            const f32 nX{ (2.0f * bitmapUV.x) - 1.0f };
            const f32 nY{ (2.0f * bitmapUV.y) - 1.0f };

            const f32 rootTerm{ 1.0f - Square(nX) - Square(nY) };
            const f32 tilt{ 1.0f / Sqrt(2) }; // 0,707...
            // We need the tilt because if we have {0, 1, 1} the reflection points straight up. In
            // that case we can never see the reflected vector
            Vec3 normal{ 0, tilt, tilt };
            f32 nZ{};
            if (rootTerm >= 0.0f) {
                nZ = Sqrt(rootTerm);
                normal = Vec3(nX, nY, nZ);
            }

            const Vec4 color{ 255.0f * 0.5f * (normal.x + 1.0f), 255.0f * 0.5f * (normal.y + 1.0f),
                              255.0f * 0.5f * (normal.z + 1.0f), 255.0f * roughness };
            *pixel++ =
                ((static_cast<u32>(color.a + 0.5f) << 24) |
                 (static_cast<u32>(color.r + 0.5f) << 16) |
                 (static_cast<u32>(color.g + 0.5f) << 8) | (static_cast<u32>(color.b + 0.5f) << 0));
        }

        row += bitmap->pitch;
    }
}

INTERNAL void
MakeSphereDiffuseMap(LoadedBitmapInfo* bitmap, f32 cx = 1.0f, f32 cy = 1.0f) {
    const f32 widthInv{ 1.0f / static_cast<f32>(bitmap->width - 1) };
    const f32 heightInv{ 1.0f / static_cast<f32>(bitmap->height - 1) };

    u8* row{ static_cast<u8*>(bitmap->memory) };
    for (i32 y{}; y < bitmap->height; ++y) {
        u32* pixel{ reinterpret_cast<u32*>(row) };
        for (i32 x{}; x < bitmap->width; ++x) {
            const Vec2 bitmapUV{ widthInv * static_cast<f32>(x), heightInv * static_cast<f32>(y) };

            const f32 nx{ cx * (2.0f * bitmapUV.x - 1.0f) };
            const f32 ny{ cy * (2.0f * bitmapUV.y - 1.0f) };

            const f32 rootTerm{ 1.0f - nx * nx - ny * ny };

            f32 alpha{};
            if (rootTerm >= 0.0f) {
                alpha = 1.0f;
            }

            const Vec3 baseColor{};
            alpha *= 255.0f;
            const Vec4 color{ alpha * baseColor.r, alpha * baseColor.g, alpha * baseColor.b,
                              alpha };

            *pixel++ = (RoundToU32(color.a) << 24) | (RoundToU32(color.r) << 16) |
                       (RoundToU32(color.g) << 8) | (RoundToU32(color.b) << 0);
        }

        row += bitmap->pitch;
    }
}

INTERNAL void
FillGroundChunk(GameState* gameState, TransientState* tranState, GroundBuff* groundBuff,
                const WorldPosition* chunkPos) {
    ASSERT(chunkPos);
    ASSERT(IsValidWorldPos(chunkPos));

    //PRINT("FillGroundChunk: chunk %d %d %d\n", chunkPos->chunkX, chunkPos->chunkY,
    //      chunkPos->chunkZ);

    auto* buff{ &groundBuff->bitmap };
    buff->alignPercentage = Vec2{ 0.5f, 0.5f };
    buff->widthOverHeight = 1.0f;

    auto groundMemory{ BeginTempMemory(&tranState->tranArena) };
    // We do ground chunks in pixel space
    // TODO: how to control ground chunk resolutions
    auto* renderGroup{ AllocRenderGroup(&tranState->tranArena, MEGABYTES(1),
                                        Vec2{ buff->width, buff->height }) };

    ScreenClear(renderGroup, Vec4{ 1.0f, 0.0f, 0.0f, 1.0f });

    //buff = groundBuff->bitmap;
    groundBuff->pos = *chunkPos;

#if 0
    // TODO: make functions for Vec2i, Vec2u to be able to do Vec2i(..., ...) * 0.5f
    //const Vec2 screenCenter{ buff->width * 0.5f, buff->height * 0.5f };
    const f32 width{ gameState->world->chunkDimInMeters.x };
    const f32 height{ gameState->world->chunkDimInMeters.y };
    Vec2 halfDim{ Vec2{ width, height } * 0.5f };
    halfDim = 2.0f * halfDim;

    for (i32 chunkOffsetY{ -1 }; chunkOffsetY <= 1; ++chunkOffsetY) {
        for (i32 chunkOffsetX{ -1 }; chunkOffsetX <= 1; ++chunkOffsetX) {
            const i32 chunkX{ chunkPos->chunkX + chunkOffsetX };
            const i32 chunkY{ chunkPos->chunkY + chunkOffsetY };
            const i32 chunkZ{ chunkPos->chunkZ };

            // TODO: better, systemic random generation
            RandSeries series{ RandSeed((chunkX * 139) + (chunkY * 593) + (chunkZ * 329)) };

            const Vec2 center{ chunkOffsetX * width, chunkOffsetY * height };

            for (i32 grassIndex{}; grassIndex < 100; ++grassIndex) {
                LoadedBitmapInfo* stamp;
                if (RandChoice(&series, 2)) {
                    stamp =
                        &gameState->grassBitmaps[RandChoice(&series, gameState->grassBitmaps.size)];
                } else {
                    stamp =
                        &gameState->stoneBitmaps[RandChoice(&series, gameState->stoneBitmaps.size)];
                }

                // Normalize to [-1, 1] via f(x) = 2x - 1
                //const f32 x{ RandBilateral(&series) };
                //const f32 y{ RandBilateral(&series) };

                // Casey's build evaluated the arguments in this order, so we have to do it like
                // this to preserve the exact same pattern. Weird stuff
                const f32 y{ RandBilateral(&series) };
                const f32 x{ RandBilateral(&series) };
                const Vec2 offset{ halfDim * Vec2{ x, y } };
                //const Vec2 offset{ halfDim *
                //                   Vec2{ RandBilateral(&series), RandBilateral(&series) } };

                const Vec2 pos{ center + offset };

                // TODO: height
                PushBitmap(renderGroup, stamp, Vec3{ pos, 0 }, 4.0f);
            }
        }
    }

    // Detail tufts on top of the "ground"
    for (i32 chunkOffsetY{ -1 }; chunkOffsetY <= 1; ++chunkOffsetY) {
        for (i32 chunkOffsetX{ -1 }; chunkOffsetX <= 1; ++chunkOffsetX) {
            const i32 chunkX{ chunkPos->chunkX + chunkOffsetX };
            const i32 chunkY{ chunkPos->chunkY + chunkOffsetY };
            const i32 chunkZ{ chunkPos->chunkZ };

            // TODO: better, systemic random generation
            RandSeries series{ RandSeed((chunkX * 139) + (chunkY * 593) + (chunkZ * 329)) };

            const Vec2 center{ chunkOffsetX * width, chunkOffsetY * height };

            for (i32 grassIndex{}; grassIndex < 50; ++grassIndex) {
                LoadedBitmapInfo* stamp;
                stamp = &gameState->tuftBitmaps[RandChoice(&series, gameState->tuftBitmaps.size)];

                const Vec2 offset{ halfDim *
                                   Vec2{ RandBilateral(&series), RandBilateral(&series) } };
                const Vec2 pos{ center + offset };

                PushBitmap(renderGroup, stamp, Vec3{ pos, 0 }, 0.4f);
            }
        }
    }
#endif

    RenderGroupToOutput(renderGroup, buff, gameState);
    EndTempMemory(groundMemory);
}

INTERNAL void
ClearCollisionRulesFor(GameState* gameState, i32 storageIndex) {
    PRINT("ClearCollisionRulesFor, index: %d\n", storageIndex);

    // @Speed
    // TODO: better way to remove collision rather than walking through the whole map!
    // Storing A,B and B,A would allow easy removal, see ep 70 for full explanation
    for (i32 hashBucket{}; hashBucket < gameState->collisionRuleHash.size; ++hashBucket) {
        for (auto** rule{ &gameState->collisionRuleHash[hashBucket] }; *rule;) {
            if ((*rule)->storageIndexA == storageIndex || (*rule)->storageIndexB == storageIndex) {
                auto* removedRule{ *rule };
                *rule = (*rule)->nextInHash;

                removedRule->nextInHash = gameState->firstFreeCollisionRule;
                gameState->firstFreeCollisionRule = removedRule;
            } else {
                rule = &(*rule)->nextInHash;
            }
        }
    }
}

INTERNAL void
AddCollisionRule(GameState* gameState, i32 storageIndexA, i32 storageIndexB, bool32 canCollide) {
    PRINT("AddCollisionRule A: %d, B: %d, collide: %d\n", storageIndexA, storageIndexB, canCollide);

    if (storageIndexA > storageIndexB) {
        const i32 temp{ storageIndexA };
        storageIndexA = storageIndexB;
        storageIndexB = temp;
    }

    PairWiseCollisionRule* found{};
    // TODO: Better hash func
    const i32 hashBucket{ static_cast<i32>(storageIndexA &
                                           (gameState->collisionRuleHash.size - 1)) };
    for (auto* rule{ gameState->collisionRuleHash[hashBucket] }; rule; rule = rule->nextInHash) {
        if (rule->storageIndexA == storageIndexA && rule->storageIndexB == storageIndexB) {
            found = rule;
            break;
        }
    }

    if (!found) {
        found = gameState->firstFreeCollisionRule;
        if (found) {
            gameState->firstFreeCollisionRule = found->nextInHash;
        } else {
            // Push to head always
            found = PushStruct(&gameState->worldArena, PairWiseCollisionRule);
        }

        found->nextInHash = gameState->collisionRuleHash[hashBucket];
        gameState->collisionRuleHash[hashBucket] = found;
    }

    ASSERT(found);
    // Out of memory handling?
    // Update if found earlier
    if (found) {
        found->storageIndexA = storageIndexA;
        found->storageIndexB = storageIndexB;
        found->canCollide = canCollide;
    }
}

INTERNAL void
DrawHitpoints(const SimEntity* entity, RenderGroup* group) {
    if (entity->hitPointMax >= 1) {
        const Vec2 hitpointDim{ 0.2f, 0.2f };
        const f32 spacingX{ hitpointDim.x * 1.5f };
        Vec2 hitPointPos{ -0.5f * (entity->hitPointMax - 1) * spacingX, -0.25f };
        const Vec2 dPos{ spacingX, 0.0f };

        for (i32 i{}; i < entity->hitPointMax; ++i) {
            const HitPoint* hitPoint{ &entity->hitPoints[i] };
            Vec4 color{ 1.0f, 0.0f, 0.0f, 1.0f };
            if (hitPoint->filledAmount == 0) {
                color = Vec4{ 0.2f, 0.2f, 0.2f, 1.0f };
            }

            // TODO: Height
            PushRect(group, Vec3{ hitPointPos, 0 }, hitpointDim, color);
            hitPointPos += dPos;
        }
    }
}

INTERNAL void
LoadArtAssets(ThreadContext* threadContext, GameState* gameState, GameMemory* memory) {
    // Load the original art assets if one has preordered the game
    // Although with a quick search one can find these on some public repo on Github...

    HeroBitmaps* heroBitmaps{ &gameState->heroBitmaps[0] };

    // NOTE: should come up with a better way of getting the offsets for the correct align

    const auto readFileFunc{ memory->exports.DEBUGReadFile };

    // TODO: This should really be a runtime property...
    // Will be at some point :)
#if HANDMADE_USE_REAL_ASSETS
    gameState->grassBitmaps[0] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/grass00.bmp");
    gameState->grassBitmaps[1] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/grass01.bmp");

    gameState->stoneBitmaps[0] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/ground00.bmp");
    gameState->stoneBitmaps[1] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/ground01.bmp");
    gameState->stoneBitmaps[2] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/ground02.bmp");
    gameState->stoneBitmaps[3] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/ground03.bmp");

    gameState->tuftBitmaps[0] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/tuft00.bmp");
    gameState->tuftBitmaps[1] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/tuft01.bmp");
    gameState->tuftBitmaps[2] =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/tuft02.bmp");

    gameState->background =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_background.bmp");

    gameState->tree =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/tree00.bmp", { 40, 80 });

    gameState->shadow = DEBUGLoadBMP(threadContext, readFileFunc,
                                     "original/test/test_hero_shadow.bmp", { 72, 182 });

    gameState->stairwell = DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/rock02.bmp");

    gameState->sword =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test2/rock03.bmp", { 29, 10 });

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_front_head.bmp");
    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_front_cape.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_front_torso.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 72, 182 });
    ++heroBitmaps;

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_left_head.bmp");
    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_left_cape.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_left_torso.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 72, 182 });
    ++heroBitmaps;

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_back_head.bmp");
    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_back_cape.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_back_torso.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 72, 182 });
    ++heroBitmaps;

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_right_head.bmp");
    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_right_cape.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "original/test/test_hero_right_torso.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 72, 182 });

#else

    gameState->background =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/test_background.bmp");

    // TODO: these just fail because we don't have a the bitmaps yet
    // Doesn't crash the game though
    gameState->tree = DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test2/tree.bmp");
    gameState->shadow = DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/shadow.bmp");

    //gameState->sword = DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test2/sword.bmp");

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_head_forward.bmp");

    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_cape_placeholder.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_torso_forward.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 48, 100 });
    ++heroBitmaps;

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_head_left.bmp");
    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_cape_placeholder.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_torso_left.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 46, 104 });
    ++heroBitmaps;

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_head_backward.bmp");
    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_cape_placeholder.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_torso_backward.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 42, 100 });
    ++heroBitmaps;

    heroBitmaps->head =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_head_right.bmp");
    heroBitmaps->cape =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_cape_placeholder.bmp");
    heroBitmaps->torso =
        DEBUGLoadBMP(threadContext, readFileFunc, "handmade/test/player_torso_right.bmp");
    SetTopDownAlign(heroBitmaps, Vec2{ 44, 104 });
#endif
}

INTERNAL void
InitGameState(ThreadContext* threadContext, GameState* gameState, GameMemory* memory,
              OffScreenBuffer* screenBuff) {
    ASSERT(sizeof(GameState) <= memory->permanentStorageSize);
    ArenaInit(&gameState->worldArena,
              static_cast<u8*>(memory->permanentStorage) + sizeof(GameState),
              memory->permanentStorageSize - sizeof(GameState));
    PRINT("GameState size: %d (%.3f mb)\n", sizeof(GameState),
          sizeof(GameState) / (1024.0f * 1024.0f));

    gameState->world = PushStruct(&gameState->worldArena, World);
    World* world{ gameState->world };

    gameState->typicalFloorHeight = 3.0f;

    const i32 groundBuffWidth{ 256 }; // 256 / 32 = 8, aligns with metersToPixels
    const i32 groundBuffHeight{ 256 };

    // @Remove
    const f32 pixelsToMeters{ 1.0f / 42.0f };
    const Vec3 chunkDimInMeters{ pixelsToMeters * groundBuffWidth,
                                 pixelsToMeters * groundBuffHeight, gameState->typicalFloorHeight };
    InitWorld(world, chunkDimInMeters);

    // IMPORTANT: This now determines the actual pixel size of the tiles!
    //const i32 tileSideInPixels{ 60 };
    //gameState->metersToPixels = static_cast<f32>(tileSideInPixels) /
    //world->tileSideInMeters;

    // NOTE: reserve slot 0 for null entity
    // TODO: consider removing if there is no use case as this has caused a bit of problems
    // with all sorts of stuff
    AddLowEntity(gameState, EntityType::NON_EXISTENT, NullWorldPos());

    // @Remove
    const f32 tileSideInMeters{ 1.4f };
    const f32 tileDepthInMeters{ 3.0f };

    gameState->nullCollision = MakeNullCollision(gameState);
    gameState->swordCollision = MakeSimpleCollision(gameState, 0.8f, 0.75f, 0.1f);
    gameState->stairwellCollision = MakeSimpleCollision(
        gameState, tileSideInMeters, tileSideInMeters * 2.0f, tileDepthInMeters * 1.1f);
    gameState->monsterCollision = MakeSimpleCollision(gameState, 1.0f, 0.5f, 0.5f);
    gameState->familiarCollision = MakeSimpleCollision(gameState, 1.0f, 0.5f, 0.5f);
    gameState->heroCollision = MakeSimpleCollision(gameState, 1.0f, 0.5f, 0.5f);
    gameState->wallCollision =
        MakeSimpleCollision(gameState, tileSideInMeters, tileSideInMeters, tileDepthInMeters);
    gameState->standardRoomCollision =
        MakeSimpleCollision(gameState, tileSideInMeters * tiles_Per_Width,
                            tileSideInMeters * tiles_Per_Height, tileDepthInMeters * 0.9f);

    // Changed to false after initializing one player
    gameState->startWithAPlayer = true;
    gameState->allowUnlimitedJumps = true;

    LoadArtAssets(threadContext, gameState, memory);

    // TODO: store in GameState?
    RandSeries series{ RandSeed(1234) };

    const i32 screenBaseX{};
    const i32 screenBaseY{};
    const i32 screenBaseZ{};

    i32 screenX{ screenBaseX };
    i32 screenY{ screenBaseY };
    i32 absTileZ{ screenBaseZ };

    // TODO: Replace all this with real world generation!
    bool32 doorLeft{};
    bool32 doorRight{};
    bool32 doorTop{};
    bool32 doorBottom{};
    bool32 doorUp{};
    bool32 doorDown{};

    i32 wallsAdded{};
    i32 stairsAdded{};

    for (i32 screenIndex{}; screenIndex < 2000; ++screenIndex) {
#if 1
        u32 doorDirection{ RandChoice(&series, (doorUp || doorDown) ? 2 : 4) };
#else
        const u32 doorDirection{ RandChoice(&series, 2) };
#endif

        // @Remove
        //doorDirection = 3;

        bool32 createdZDoor{};

        if (doorDirection == 3) {
            createdZDoor = true;
            doorDown = true;
        } else if (doorDirection == 2) {
            createdZDoor = true;
            doorUp = true;
        } else if (doorDirection == 1) {
            doorRight = true;
        } else {
            doorTop = true;
        }

        AddStandardRoom(gameState, (screenX * tiles_Per_Width) + (tiles_Per_Width / 2),
                        (screenY * tiles_Per_Height) + (tiles_Per_Height / 2), absTileZ);

        for (i32 tileY{}; tileY < tiles_Per_Height; ++tileY) {
            for (i32 tileX{}; tileX < tiles_Per_Width; ++tileX) {
                const i32 absTileX{ screenX * tiles_Per_Width + tileX };
                const i32 absTileY{ screenY * tiles_Per_Height + tileY };

                bool32 shouldBeDoor{};

                if ((tileX == 0) && (!doorLeft || (tileY != (tiles_Per_Height / 2)))) {
                    shouldBeDoor = true;
                }

                if ((tileX == (tiles_Per_Width - 1)) &&
                    (!doorRight || (tileY != (tiles_Per_Height / 2)))) {
                    shouldBeDoor = true;
                }

                if ((tileY == 0) && (!doorBottom || (tileX != (tiles_Per_Width / 2)))) {
                    shouldBeDoor = true;
                }

                if ((tileY == (tiles_Per_Height - 1)) &&
                    (!doorTop || (tileX != (tiles_Per_Width / 2)))) {
                    shouldBeDoor = true;
                }

                if (shouldBeDoor) {
                    AddWall(gameState, absTileX, absTileY, absTileZ);
                    ++wallsAdded;
                } else if (createdZDoor) {
                    if (((absTileZ % 2) && (tileX == 10) && (tileY == 5)) ||
                        (!(absTileZ % 2) && (tileX == 4) && (tileY == 5))) {
                        AddStair(gameState, absTileX, absTileY, doorDown ? absTileZ - 1 : absTileZ);
                        ++stairsAdded;
                    }
                }
            }
        }

        doorLeft = doorRight;
        doorBottom = doorTop;

        if (createdZDoor) {
            doorDown = !doorDown;
            doorUp = !doorUp;
        } else {
            doorUp = false;
            doorDown = false;
        }

        doorRight = false;
        doorTop = false;

        if (doorDirection == 3) {
            absTileZ -= 1;
        } else if (doorDirection == 2) {
            absTileZ += 1;
        } else if (doorDirection == 1) {
            screenX += 1;
        } else {
            screenY += 1;
        }
    }

    PRINT("Walls added: %d\n", wallsAdded);
    PRINT("Stairs added: %d\n", stairsAdded);

    const i32 cameraTileX{ screenBaseX * tiles_Per_Width + (tiles_Per_Width / 2) };
    const i32 cameraTileY{ screenBaseY * tiles_Per_Height + (tiles_Per_Height / 2) };
    const i32 cameraTileZ{ screenBaseZ };
    WorldPosition newCameraPos{ ChunkPositionFromTilePosition(world, cameraTileX, cameraTileY,
                                                              cameraTileZ) };
    gameState->cameraPos = newCameraPos;

    // Add other entities

    AddMonster(gameState, cameraTileX + 4, cameraTileY, cameraTileZ);

    const i32 familiarCount{ 1 }; // 10

    for (i32 i{}; i < familiarCount; ++i) {
        const i32 familiarOffsetX{ RandRange(&series, -7, 7) };
        const i32 familiarOffsetY{ RandRange(&series, -3, -1) };
        if (familiarOffsetX && familiarOffsetY) {
            AddFamiliar(gameState, cameraTileX + familiarOffsetX, cameraTileY + familiarOffsetY,
                        cameraTileZ);
        }
    }

    //AddFamiliar(gameState, cameraTileX - 2, cameraTileY + 1, cameraTileZ);

    // Atm SetCamera has to be called at the end if there is no player at the start
    // This is because we don't call SetCamera after this function if there is no player
    //WorldPosition cameraPos{ ChunkPositionFromTilePosition(world, cameraTileX,
    //cameraTileY,
    //                                                       cameraTileZ) };
    //SetCamera(gameState, cameraPos);

    PRINT("Entity count after InitGameState: %d\n", gameState->lowEntityCount);

    // TODO: maybe make platform set this?
    memory->isInitialized = true;
}

// NOTE: use extern "C" to avoid name mangling
extern "C" UPDATE_AND_RENDER(UpdateAndRender) {
    // TODO: Find another way preferrably
    // Apparently not :)
    gThreadContext = threadContext;
    //gMemory = memory;

    //#if HANDMADE_INTERNAL
    gDebugMemory = memory;
    //#endif

    BEGIN_TIMED_BLOCK(UpdateAndRender);

    // NOTE: this macro depends on the order of the buttons inside InputButtons
    ASSERT(&input->playerInputs[0].terminator - &input->playerInputs[0].buttons[0] ==
           ARRAY_COUNT(input->playerInputs[0].buttons) - 1);
    ASSERT(&input->mouseButtons.terminator - &input->mouseButtons.buttons[0] ==
           ARRAY_COUNT(input->mouseButtons.buttons) - 1);

    const f32 deltaTime{ input->frameDeltaTime };

    GameState* gameState{ static_cast<GameState*>(memory->permanentStorage) };
    ASSERT(sizeof(TransientState) <= memory->transientStorageSize);
    // Funny, casey uses C-style casts so he had a nasty typo, he accidentally had the size
    // here not the actual start of the storage -> DON'T use C-style casts!
    //TransientState* tranState{ (TransientState*)memory->transientStorageSize };
    // static_cast would not allow the cast here, we would have to use reinterpret_cast
    TransientState* tranState{ static_cast<TransientState*>(memory->transientStorage) };

    if (gameState->requestFullGameReset) {
        PRINT("FULL RESET!\n");
        gameState->requestFullGameReset = false;

        //*gameState = {};
        ZeroMem(memory->permanentStorage, memory->permanentStorageSize);
        memory->isInitialized = false;

        // TODO: Seperate tranState resetting from this full reset?
        ZeroMem(memory->transientStorage, memory->transientStorageSize);
        tranState->isInitialized = false;

        ASSERT(IsMemZeroed(memory->permanentStorage, memory->permanentStorageSize));
        ASSERT(IsMemZeroed(memory->transientStorage, memory->transientStorageSize));
    }

    if (!memory->isInitialized) {
        ASSERT(IsMemZeroed(memory->permanentStorage, memory->permanentStorageSize));

        InitGameState(threadContext, gameState, memory, screenBuff);
    }

    if (!tranState->isInitialized) {
        ASSERT(IsMemZeroed(memory->transientStorage, memory->transientStorageSize));

        ArenaInit(&tranState->tranArena,
                  static_cast<u8*>(memory->transientStorage) + sizeof(TransientState),
                  memory->transientStorageSize - sizeof(TransientState));

        /// Ground buffs
        // @Duplicate
        const i32 groundBuffWidth{ 256 }; // 256 / 32 = 8, aligns with metersToPixels
        const i32 groundBuffHeight{ 256 };

        tranState->groundBuffCount = 256; // lower will cause trashing
        tranState->groundBuffs =
            PushArray(&tranState->tranArena, tranState->groundBuffCount, GroundBuff);

        for (i32 i{}; i < tranState->groundBuffCount; ++i) {
            auto* groundBuff{ &tranState->groundBuffs[i] };
            groundBuff->bitmap =
                MakeEmptyBitmap(&tranState->tranArena, groundBuffWidth, groundBuffHeight, false);
            groundBuff->pos = NullWorldPos();
        }

        gameState->testDiffuse = MakeEmptyBitmap(&tranState->tranArena, 256, 256, false);
        DrawRect(&gameState->testDiffuse, Vec2{},
                 Vec2{ gameState->testDiffuse.width, gameState->testDiffuse.height },
                 Vec4{ 0.5, 0.5, 0.5, 1 });
        gameState->testNormal = MakeEmptyBitmap(&tranState->tranArena, gameState->testDiffuse.width,
                                                gameState->testDiffuse.height, false);
        MakeSphereNormalMap(&gameState->testNormal, 0.0f);
        MakeSphereDiffuseMap(&gameState->testDiffuse);

        tranState->envMapWidth = 512;
        tranState->envMapHeight = 256;

        for (i32 i{}; i < tranState->envMaps.size; ++i) {
            auto* map{ &tranState->envMaps[i] };
            i32 width{ tranState->envMapWidth };
            i32 height{ tranState->envMapHeight };
            for (i32 lodIndex{}; lodIndex < map->lod.size; ++lodIndex) {
                map->lod[lodIndex] = MakeEmptyBitmap(&tranState->tranArena, width, height, false);
                width >>= 1;
                height >>= 1;
            }
        }

        tranState->isInitialized = true;
    }

#if 0
    if (input->executableReloaded) {
        for (i32 groundBuffIndex{}; groundBuffIndex < tranState->groundBuffCount;
             ++groundBuffIndex) {
            auto* groundBuff{ &tranState->groundBuffs[groundBuffIndex] };
            //groundBuff->memoryBitmap = nullptr; // We assign memory locations for these above
            groundBuff->pos = NullWorldPos();
        }
    }
#endif

    World* world{ gameState->world };

    for (i32 controllerIndex{}; controllerIndex < ARRAY_COUNT(input->playerInputs);
         ++controllerIndex) {
        // TODO: Why are we namespacing if we end up doing this...
        using namespace hm_input;

        const auto* buttons{ &input->playerInputs[controllerIndex] };
        auto* controlled{ &gameState->controlledHeroes[controllerIndex] };

        const bool32 shiftPressed{ ActionPressed(&buttons->shift) };
        const bool32 ctrlPressed{ ActionPressed(&buttons->ctrl) };

        if (controlled->entityIndex == 0) {
            if (ActionJustPressed(&buttons->enter) || gameState->startWithAPlayer) {
                if (gameState->startWithAPlayer) {
                    gameState->startWithAPlayer = false;
                }

                *controlled = {};
                const auto player{ AddPlayer(gameState) };
                controlled->entityIndex = player.lowIndex;
            }
        } else {
            // Be careful not to clear the index
            const i32 entityIndex{ controlled->entityIndex };
            *controlled = {};
            controlled->entityIndex = entityIndex;

            /// Input

            // Need to check the type as we have the null entity...
            //if (controllingEntity.low->type != EntityType::NON_EXISTENT) {
            if (ActionPressed(&buttons->up)) {
                controlled->ddP.y = 1.0f;
            }
            if (ActionPressed(&buttons->down)) {
                controlled->ddP.y = -1.0f;
            }
            if (ActionPressed(&buttons->left)) {
                controlled->ddP.x = -1.0f;
            }
            if (ActionPressed(&buttons->right)) {
                controlled->ddP.x = 1.0f;
            }

            // Jump
            if (ActionJustPressed(&buttons->space)) {
                if (ctrlPressed) {
                    gameState->allowUnlimitedJumps = !gameState->allowUnlimitedJumps;
                    if (gameState->allowUnlimitedJumps) {
                        PRINT("Unlimited jumps!\n");
                    } else {
                        PRINT("No multiple jumps!\n");
                    }
                } else {
                    if (controlled->dZ == 0.0f) {
                        controlled->dZ = 3.0f;
                    }
                }
            }

            // Sprint
            if (shiftPressed) {
                controlled->sprint = true;
            }

            // Reset position if we get stuck
            if (ActionJustPressed(&buttons->R)) {
                // Shift means resetting the sword
                if (shiftPressed) {
                    // Full reset of game, at the start of the next frame
                    if (ctrlPressed) {
                        // TODO: store in controlledHero or no?
                        gameState->requestFullGameReset = true;
                        PRINT("Full game reset requested!\n");
                    } else {
                        controlled->requestSwordReset = true;
                    }

                } else {
                    controlled->requestHeroReset = true;
                }
            }

            if (ActionJustPressed(&buttons->F5)) {
                gameState->requestFullGameReset = true;
                PRINT("Full game reset requested!\n");
            }

            if (ActionJustPressed(&buttons->F)) {
                if (shiftPressed) {
                    controlled->requestFamiliarReset = true;
                } else {
                    controlled->requestFamiliarStopFollow = true;
                }
            }

#if 0
            // Sword
            if (ActionJustPressed(&buttons->actionUp)) {
                controlled->dSword.y = 1.0f;
            }
            if (ActionJustPressed(&buttons->actionDown)) {
                controlled->dSword.y = -1.0f;
            }
            if (ActionJustPressed(&buttons->actionLeft)) {
                controlled->dSword.x = -1.0f;
            }
            if (ActionJustPressed(&buttons->actionRight)) {
                controlled->dSword.x = 1.0f;
            }
#else
            // @Debug
            f32 zoomRate{};

            if (ActionPressed(&buttons->actionUp)) {
                if (shiftPressed) {
                    zoomRate = -15.0f;
                } else {
                    zoomRate = -5.0f;
                }
            }
            if (ActionPressed(&buttons->actionDown)) {
                if (shiftPressed) {
                    zoomRate = 15.0f;
                } else {
                    zoomRate = 5.0f;
                }
            }

            gameState->zOffset += zoomRate * deltaTime;
            gameState->zOffset = Clamp(-25, gameState->zOffset, 10);
#endif

            // @Debug
            if (ActionJustPressed(&buttons->right)) {
                if (ctrlPressed) {
                    gameState->showCollisionBoxes = !gameState->showCollisionBoxes;
                }
            }

            // The separation of handling input and moving the player is not yet clear
            //MoveEntity(gameState, controllingEntity, controllerIndex, inputButtons,
            //           acceleration, deltaTime);

            // TODO: disabled for now
            // Only the first player can do certain operations
            // Switching z index
            //if (controllerIndex == 0) {
            //    if (ActionJustPressed(&inputButtons->Z)) {
            //        if (ActionPressed(&inputButtons->shift)) {
            //            controllingEntity.low->pos.chunkZ =
            //                WorldPositionModifyZChecked(world,
            //                &controllingEntity.low->pos, -1);
            //        } else {
            //            controllingEntity.low->pos.chunkZ =
            //                WorldPositionModifyZChecked(world,
            //                &controllingEntity.low->pos, 1);
            //        }
            //    }
            //}
            //}
        }
    }

    // Copy the OS sent screen buff info into our format
    LoadedBitmapInfo drawBuff_{};
    LoadedBitmapInfo* drawBuff{ &drawBuff_ };
    drawBuff->width = screenBuff->width;
    drawBuff->height = screenBuff->height;
    drawBuff->pitch = screenBuff->pitch;
    drawBuff->memory = screenBuff->memory;

    /// Render stuff
    auto renderMemory{ BeginTempMemory(&tranState->tranArena) };
    auto* renderGroup{ AllocRenderGroup(&tranState->tranArena, MEGABYTES(4),
                                        Vec2{ drawBuff->width, drawBuff->height }) };

    // @Debug, @Hack, doesn't update rects correctly
    const f32 newCameraDist{ renderGroup->renderCamera.cameraDistAboveTarget + gameState->zOffset };
    renderGroup->renderCamera.cameraDistAboveTarget = Clamp(5.0f, newCameraDist, 100.0f);
    //PRINT("renderCamera distAboveTarget %.2f\n", renderGroup->renderCamera.cameraDistAboveTarget);

    // Clear screen
    //DrawRect(drawBuff, Vec2{},
    //         Vec2{ static_cast<f32>(drawBuff->width), static_cast<f32>(drawBuff->height) }, 1.0f,
    //         0.0f, 1.0f);
    const Vec4 clearColor{ 0.25f, 0.25f, 0.25f, 1.0f };
    ScreenClear(renderGroup, clearColor);

    const Vec2 screenCenter{ drawBuff->width * 0.5f, drawBuff->height * 0.5f };

    const auto screenBounds{ GetCameraRectAtTarget(renderGroup) };
    Rect3 cameraBoundsInMeters{ RectMinMax(Vec3{ screenBounds.min, 0 },
                                           Vec3{ screenBounds.max, 0 }) };
    // TODO: make these numbers more formal, affects ground buff generation as well
    // Now from current, 3 floors down and 1 up also, so 5 levels in total
    cameraBoundsInMeters.min.z = -3.0f * gameState->typicalFloorHeight;
    cameraBoundsInMeters.max.z = 1.0f * gameState->typicalFloorHeight;

    /// Ground buffs rendering
    // TODO: Why are we doing this after FillGroundChunk, Casey does earlier
    // Is it because we don't want to lag 1 frame behind on these?

#if 1
    for (i32 groundBuffIndex{}; groundBuffIndex < tranState->groundBuffCount; ++groundBuffIndex) {
        auto* groundBuff{ &tranState->groundBuffs[groundBuffIndex] };
        ASSERT(groundBuff);
        if (IsValidWorldPos(&groundBuff->pos)) {
            //auto bitmap{ tranState->groundBitmapTemplate };
            //bitmap.memory = groundBuff->memoryBitmap;
            //ASSERT(bitmap.memory);
            auto* bitmap{ &groundBuff->bitmap };
            ASSERT(bitmap->memory);

            const Vec3 posDelta{ SubtractWorldPos(world, &groundBuff->pos, &gameState->cameraPos) };
            if (posDelta.z >= -1.0f && posDelta.z < 1.0f) {
                auto* basis{ PushStruct(&tranState->tranArena, RenderBasis) };
                renderGroup->defaultBasis = basis;
                basis->pos = posDelta;

                const f32 groundSideInMeters{ world->chunkDimInMeters.x };
                PushBitmap(renderGroup, bitmap, Vec3{}, groundSideInMeters);
                // We can just push the outline here as it overlaps with the just pushed ground
                // buffer bitmaps, thickness is parametrized now
                // @Re-enable
                PushRectOutline(renderGroup, {}, Vec2{ groundSideInMeters, groundSideInMeters },
                                Vec4{ 1, 1, 0, 1 });
            }
        }
    }

    /// Ground chunks update
    {
        const WorldPosition minChunk{ MapIntoChunkSpace(
            world, gameState->cameraPos, Vec3{ GetMinCorner(cameraBoundsInMeters) }) };
        const WorldPosition maxChunk{ MapIntoChunkSpace(
            world, gameState->cameraPos, Vec3{ GetMaxCorner(cameraBoundsInMeters) }) };

        for (i32 chunkZ{ minChunk.chunkZ }; chunkZ <= maxChunk.chunkZ; ++chunkZ) {
            for (i32 chunkY{ minChunk.chunkY }; chunkY <= maxChunk.chunkY; ++chunkY) {
                for (i32 chunkX{ minChunk.chunkX }; chunkX <= maxChunk.chunkX; ++chunkX) {
                    //auto* chunk{ GetWorldChunk(world, chunkX, chunkY, chunkZ) };
                    //if (chunk) {
                    const auto chunkCenter{ CenteredChunkPoint(chunkX, chunkY, chunkZ) };

                    // @Speed, it's terrible!
                    f32 furthestBuffLengthSq{};
                    GroundBuff* furthestBuff{};
                    for (i32 groundBuffIndex{}; groundBuffIndex < tranState->groundBuffCount;
                         ++groundBuffIndex) {
                        auto* groundBuff{ &tranState->groundBuffs[groundBuffIndex] };
                        if (AreOnSameChunk(world, &groundBuff->pos, &chunkCenter)) {
                            furthestBuff = nullptr;
                            break;
                        } else if (IsValidWorldPos(&groundBuff->pos)) {
                            // Check if we evict this already filled buff for a new one
                            const Vec3 relPos{ SubtractWorldPos(world, &groundBuff->pos,
                                                                &gameState->cameraPos) };
                            const f32 buffDistSq{ LengthSq(relPos.xy) };
                            if (furthestBuffLengthSq < buffDistSq) {
                                furthestBuffLengthSq = buffDistSq;
                                furthestBuff = groundBuff;
                            }
                        } else {
                            // Found an empty one!
                            furthestBuffLengthSq = F32_MAX;
                            furthestBuff = groundBuff;
                            // break here?
                        }
                    }

                    if (furthestBuff) {
                        FillGroundChunk(gameState, tranState, furthestBuff, &chunkCenter);
                    }
                }
                //}
            }
        }
    }
#endif

    // TODO: how big? upper and bottom floors?
    const Vec3 simBoundsExpansion{ 15.0f, 15.0f, 0 };
    const Rect3 cameraBoundsSim{ AddRadiusTo(cameraBoundsInMeters, simBoundsExpansion) };

    TempMemory simMemory{ BeginTempMemory(&tranState->tranArena) };
    auto* simRegion{ BeginSim(gameState, &tranState->tranArena, world, gameState->cameraPos,
                              cameraBoundsSim, deltaTime) };
    // We can adjust the sim region center now
    const WorldPosition simCenterPos{ gameState->cameraPos };
    const Vec3 cameraPos{ SubtractWorldPos(simRegion->world, &gameState->cameraPos,
                                           &simCenterPos) };

    auto* basis{ PushStruct(&tranState->tranArena, RenderBasis) };
    *basis = {};
    renderGroup->defaultBasis = basis;
    // @Debug, investigating sim region bug
    PushRectOutline(renderGroup, Vec3{}, GetDim(screenBounds)); // White
    //PushRectOutline(renderGroup, Vec3{}, GetDim(cameraBoundsInMeters).xy, Vec4{ 0, 1, 1, 1 });
    PushRectOutline(renderGroup, Vec3{}, GetDim(cameraBoundsSim).xy, Vec4{ 0, 1, 1, 1 }); // Cyan
    PushRectOutline(renderGroup, Vec3{}, GetDim(simRegion->updatableBounds).xy, Vec4{});  // Black
    PushRectOutline(renderGroup, Vec3{}, GetDim(simRegion->bounds).xy, Vec4{ 0.5, 0, 0, 1 }); // Red

// @Debug printing
#if 0
    const auto player{ GetLowEntity(gameState, gameState->cameraFollowingEntityIndex) };
    if (IsValidWorldPos(player->pos)) {
        PRINT("\n");

        PRINT_U32("chunkX: ", player->pos.chunkX);
        PRINT_U32("chunkY: ", player->pos.chunkY);
        PRINT_U32("chunkZ: ", player->pos.chunkZ);

        //PRINT_U32("chunkRelativeX: ", chunkPos.chunkRelativeTileX);
        //PRINT_U32("chunkRelativeY: ", chunkPos.chunkRelativeTileY);

        PRINT_F32("tileRelX: ", player->pos.offset_.x);
        PRINT_F32("tileRelY: ", player->pos.offset_.y);
    }

    PRINT("\n");
    PRINT_I32("Camera pos X: ", gameState->cameraPos.chunkX);
    PRINT_I32("Camera pos Y: ", gameState->cameraPos.chunkY);
    PRINT_I32("Camera pos Z: ", gameState->cameraPos.chunkZ);
    PRINT("\n");

    PRINT_F32("Camera pos offset X: ", gameState->cameraPos.offset_.y);
    PRINT_F32("Camera pos offset Y: ", gameState->cameraPos.offset_.x);
#endif

    /// Background

    //#if 0
    //DrawBitmap(drawBuff, &gameState->background, 0, 0);
    //#else
    //DrawRect(drawBuff, Vec2{},
    //         Vec2{ static_cast<f32>(drawBuff->width), static_cast<f32>(drawBuff->height)
    //         }, 0.5f, 0.5f, 0.5f);
    //#endif

    /// Simulation

    for (i32 i{}; i < simRegion->entityCount; ++i) {
        auto* entity{ &simRegion->entities[i] };
        if (!entity->updatable) {
            continue;
        }

        // TODO: This is wrong, compute after update
        f32 shadowAlpha{ 1.0f - (0.5f * entity->pos.z) };
        if (shadowAlpha < 0) {
            shadowAlpha = 0.0f;
        }

        // Gets set for each entity
        MoveSpec moveSpec{ DefaultMoveSpec() };
        Vec3 ddP{};

        RenderBasis* renderBasis{ PushStruct(&tranState->tranArena, RenderBasis) };
        renderGroup->defaultBasis = renderBasis;

        // Alpha for entities' visibility
        const auto cameraRelGroundPos{ GetEntityGroundPoint(entity) - cameraPos };

        // TODO: tune these according to cameraBoundsInMeters
        // NOTE: order of declarations is the logical order
        const f32 fadeEndZTop{ 0.85f * gameState->typicalFloorHeight };
        const f32 fadeStartZTop{ 0.5f * gameState->typicalFloorHeight };
        // The ground is here between these
        const f32 fadeStartZBottom{ -2.0f * gameState->typicalFloorHeight };
        const f32 fadeEndZBottom{ -2.25f * gameState->typicalFloorHeight };
        renderGroup->globalAlpha = 1.0f;

        if (cameraRelGroundPos.z > fadeStartZTop) {
            renderGroup->globalAlpha =
                Clamp01MapToRange(fadeEndZTop, cameraRelGroundPos.z, fadeStartZTop);
        } else if (cameraRelGroundPos.z < fadeStartZBottom) {
            renderGroup->globalAlpha =
                Clamp01MapToRange(fadeEndZBottom, cameraRelGroundPos.z, fadeStartZBottom);
        }

        auto* heroBitmaps{ &gameState->heroBitmaps[entity->facingDir] };

        switch (entity->type) {
        case EntityType::WALL: {
            // Tree bitmaps
            PushBitmap(renderGroup, &gameState->tree, Vec3{}, 2.5f);
        } break;

        case EntityType::STAIRWELL: {
            PushRect(renderGroup, Vec3{}, entity->walkableDim, Vec4{ 1, 1, 0, 1 });
            PushRect(renderGroup, Vec3{ 0, 0, entity->walkableHeight }, entity->walkableDim,
                     Vec4{ 1, 0.5f, 0, 1 });
        } break;

        case EntityType::HERO: {
            for (i32 controlIndex{}; controlIndex < gameState->controlledHeroes.size;
                 ++controlIndex) {
                auto* controlled{ &gameState->controlledHeroes[controlIndex] };
                // Confirm we are the one controlling
                if (entity->storageIndex == controlled->entityIndex) {
                    // Reset, done in EndSim as we kind of have to for now
                    //if (controlled->requestHeroReset) {
                    //    PRINT("Request reset!\n");
                    //    auto* lowEntity{ GetLowEntity(gameState, entity->storageIndex)
                    //    }; ChangeEntityLocation(world, &gameState->worldArena,
                    //    entity->storageIndex,
                    //                         lowEntity, lowEntity->startingPos);
                    //
                    //    continue;
                    //}

                    // Don't allow jumping if not on ground
                    // We don't touch anything here because MoveEntity handles all the
                    // flags when doing the simulation A plain read is sufficient here
                    if (controlled->dZ != 0.0f) {
                        if (IsSet(entity, SimEntityFlags::Z_SUPPORTED) ||
                            gameState->allowUnlimitedJumps) { // && entity->pos.z == 0.0f
                            entity->velocity.z = controlled->dZ;
                        }
                    }

                    moveSpec.speed = 30.0f;
                    if (controlled->sprint) {
                        moveSpec.speed *= 2.0f;
                    }

                    moveSpec.unitMaxAccelVector = true;
                    moveSpec.drag = 4.0f;
                    ddP = Vec3{ controlled->ddP.x, controlled->ddP.y, 0 };

                    /// Other actions ///

                    // Sword
                    if (controlled->dSword != Vec3::ZERO) {
                        auto* sword{ entity->sword.ptr };
                        if (sword && IsSet(sword, SimEntityFlags::NON_SPATIAL)) {
                            PRINT("Used sword!\n");
                            sword->distanceLimit = 6.0f;
                            const f32 swordVel{ 8.0f };
                            MakeEntitySpatial(sword, entity->pos, controlled->dSword * swordVel);
                            AddCollisionRule(gameState, sword->storageIndex, entity->storageIndex,
                                             false);
                        }
                    }
                }
            }

            // @Hack
            const f32 heroSizeC{ 2.5f };
            PushBitmap(renderGroup, &gameState->shadow, Vec3{}, 1.0f * heroSizeC,
                       Vec4{ 1, 1, 1, shadowAlpha });
            PushBitmap(renderGroup, &heroBitmaps->torso, Vec3{}, 1.2f * heroSizeC);
            PushBitmap(renderGroup, &heroBitmaps->cape, Vec3{}, 1.2f * heroSizeC);
            PushBitmap(renderGroup, &heroBitmaps->head, Vec3{}, 1.2f * heroSizeC);

            DrawHitpoints(entity, renderGroup);
        } break;

        case EntityType::MONSTER: {
            PushBitmap(renderGroup, &gameState->shadow, Vec3{}, 3.5f, Vec4{ 1, 1, 1, shadowAlpha });
            PushBitmap(renderGroup, &heroBitmaps->torso, Vec3{}, 3.5f);

            DrawHitpoints(entity, renderGroup);
        } break;

        case EntityType::FAMILIAR: {
            if (entity->followingHero) {
                SimEntity* closestHero{};
                const f32 maxDist{ 10.0f };
                f32 closestHeroDSq{ Square(maxDist) };

                // TODO: naive solution, BAD
                SimEntity* testEntity{ simRegion->entities };
                for (i32 testIndex{}; testIndex < simRegion->entityCount;
                     ++testIndex, ++testEntity) {
                    if (testEntity->type == EntityType::HERO) {
                        const f32 testDSq{ LengthSq(testEntity->pos - entity->pos) };
                        if (testDSq < closestHeroDSq) {
                            closestHero = testEntity;
                            closestHeroDSq = testDSq;
                            // Updated every frame we find the hero
                            closestHero->familiarIndex = closestHero->storageIndex;
                        }
                    }
                }

                const f32 stopDistSq{ Square(2.25f) }; // Dist of 2.25f
                Vec3 acceleration{};

                if (closestHero && closestHeroDSq > stopDistSq) {
                    const f32 speed{ 0.5f };
                    const f32 oneOverLength{ speed / Sqrt(closestHeroDSq) };
                    acceleration = (closestHero->pos - entity->pos) * oneOverLength;
                    //PRINT_F32("before: closestHeroDSq: ", closestHeroDSq);
                    //PRINT_F32("before: acceleration.x: ", acceleration.x);
                    //PRINT_F32("before: acceleration.y: ", acceleration.y);
                    if (closestHeroDSq > 17.0f) {
                        acceleration *= 1.75f;
                    }

                    //PRINT_F32("before: acceleration.x: ", acceleration.x);
                    //PRINT_F32("before: acceleration.y: ", acceleration.y);
                    //PRINT("\n");
                }

                moveSpec.speed = 50.0f;
                moveSpec.drag = 8.0f;

                ddP = acceleration;
            }

            // Head bob
            const f32 bobSpeed{ 3.5f };
            entity->tBob += deltaTime * bobSpeed;
            if (entity->tBob > (2.0f * PI32f)) {
                entity->tBob -= (2.0f * PI32f);
            }

            const f32 bobSin{ Sin(entity->tBob) };
            const f32 newShadowAlpha{ (shadowAlpha * 0.5f) + (0.15f * bobSin) };
            const f32 bobStrength{ 0.23f }; // How big the bobbing is

            PushBitmap(renderGroup, &gameState->shadow, Vec3{}, 2.5f,
                       Vec4{ 1, 1, 1, newShadowAlpha });
            PushBitmap(renderGroup, &heroBitmaps->head, Vec3{ 0, 0, bobStrength * bobSin }, 2.5f);
        } break;

            // FIXME: this seems to not get called if we stand still and use the sword
            // at the start of the game, the sword stops working then
        case EntityType::SWORD: {
            // This doesn't affect the sword at all!
            moveSpec.speed = 0.0f;

            if (entity->distanceLimit == 0.0f) {
                MakeEntityNonSpatial(entity);
                ClearCollisionRulesFor(gameState, entity->storageIndex);
            }

            PushBitmap(renderGroup, &gameState->shadow, Vec3{}, 0.5f, Vec4{ 1, 1, 1, shadowAlpha });
            PushBitmap(renderGroup, &gameState->sword, Vec3{}, 0.5f);
        } break;

        case EntityType::SPACE: {
            for (i32 volumeIndex{}; volumeIndex < entity->collision->volumeCount; ++volumeIndex) {
                const auto* volume{ &entity->collision->volumes[volumeIndex] };
                // Outlines
                PushRectOutline(renderGroup,
                                volume->offsetPos - Vec3{ 0, 0, volume->offsetPos.z * 0.5f },
                                volume->dim.xy, Vec4{ 0.0f, 0.25f, 1.0f, 1.0f });
            }
        } break;

            INVALID_DEFAULT_CASE;
        }

        //if (entity->velocity != Vec2::ZERO || ddP != Vec2::ZERO) {
        if (!IsSet(entity, SimEntityFlags::NON_SPATIAL) &&
            IsSet(entity, SimEntityFlags::MOVEABLE)) {
            MoveEntity(gameState, simRegion, entity, moveSpec, ddP, deltaTime);
        }

        renderBasis->pos = GetEntityGroundPoint(entity);

        // @Debug
        // Pink
        const Vec4 debugColor{ 1.0f, 0.0f, 1.0f, 1.0f };
        const f32 collisionBoxScale{ 0.95f };
        if (gameState->showCollisionBoxes && entity->type != EntityType::SPACE) {
            PushCollisionBox(renderGroup, entity->collision, debugColor, collisionBoxScale);
        }

        //if (entity->type == EntityType::HERO) {
        //    PRINT_F32("Z", entity->z);
        //}
    }

    renderGroup->globalAlpha = 1.0f;

// @Debug
#if 0
    PRINT_F32("Max velocity: ", Sqrt(simRegion->maxRecordedEntityVelocitySq));
    PRINT("Max index: ", simRegion->maxRecordedEntityVelocityIndex);

    const char* typeStr{ EntityTypeToStr(simRegion->maxRecordedEntityVelocityType) };
    PRINT("Max type: ");
    PRINT(typeStr);
    PRINT("\n");
#endif

    // @Debug
    gameState->time += deltaTime;

/// Normal map stuff
#if 0
    // @Debug
    {
        Vec4 mapColor[]{
            { 1, 0, 0, 1 },
            { 0, 1, 0, 1 },
            { 0, 0, 1, 1 },
        };

        for (i32 mapIndex{}; mapIndex < tranState->envMaps.size; ++mapIndex) {
            auto* map{ &tranState->envMaps[mapIndex] };
            auto* lod{ &map->lod[0] };
            i32 checkerWidth{ 16 };
            i32 checkerHeight{ 16 };
            bool32 rowCheckerOn{};
            for (i32 y{}; y < lod->height; y += checkerHeight) {
                bool32 checkerOn{ rowCheckerOn };
                for (i32 x{}; x < lod->width; x += checkerWidth) {
                    Vec4 color{ checkerOn ? mapColor[mapIndex] : Vec4{ 0, 0, 0, 1 } };
                    Vec2 minPos{ x, y };
                    Vec2 maxPos{ minPos + Vec2{ checkerWidth, checkerHeight } };
                    DrawRect(lod, minPos, maxPos, color);
                    checkerOn = !checkerOn;
                }

                rowCheckerOn = !rowCheckerOn;
            }
        }
    }

    // Position maps
    tranState->envMaps[0].zPos = -1.5f;
    tranState->envMaps[1].zPos = 0.0f;
    tranState->envMaps[2].zPos = 1.5f;

    // @Remove
    const f32 angle{ //0.0f
                     gameState->time * 0.1f
    };
#    if 1
    const f32 disp{ Cos(angle * 5.0f) * 100.0f };
#    else
    const f32 disp{ 0 };
#    endif

    const Vec2 origin{ screenCenter };
#    if 1
    Vec2 xAxis{ Vec2{ Cos(angle * 3.0f), Sin(angle * 3.0f) } * 150.0f };
    //  (50 + (Cos(angle * 2.2f) * 50.0f)) }; // Scale via time
    Vec2 yAxis{ Perp(xAxis) };
#    else
    const f32 axisSize{ 150 };
    Vec2 xAxis{ axisSize, 0 };
    Vec2 yAxis{ 0, axisSize };
    // Wiggle
//const Vec2 origin{ screenCenter + Vec2{ Sin(angle) * 10, 0.0f } };
//const Vec2 xAxis{ (drawBuff->width * 0.5f) + 1, 0 };
//const Vec2 xAxis{ Vec2{ Cos(angle), Sin(angle) } * 100 };
//const Vec2 yAxis{ Vec2{ Cos(angle + 1.5f), Sin(angle + 0.5f) } *
//                  (100 + 50.0f * Sin(3.9f * angle)) }; // Skewing works now
#    endif

#    if 0
    const Vec4 coordinateColor{ 0.5f + 0.5f * Sin(angle * 2.9f), 0.5f + 0.5f * Sin(angle * 3.9f),
                                0.5f + 0.5f * Sin(angle * 0.9f), 0.5f + 0.5f * Sin(angle * 15.5f) };
#    else
    const Vec4 coordinateColor{ Vec4::ONE };
#    endif
    auto* coordinateSystem{ PushCoordinateSystem(
        renderGroup, Vec2{ disp, 0 } + origin - 0.5f * xAxis - 0.5f * yAxis, xAxis, yAxis,
        coordinateColor, &gameState->testDiffuse, &gameState->testNormal, &tranState->envMaps[2],
        &tranState->envMaps[1], &tranState->envMaps[0]) };
    //i32 i{};
    //for (f32 x{}; x < 1.0f; x += 0.25f) {
    //    for (f32 y{}; y < 1.0f; y += 0.25f) {
    //        coordinateSystem->points[i++] = Vec2{ x, y };
    //    }
    //}

    // @Debug
    {
        Vec2 mapPos{};
        for (i32 mapIndex{}; mapIndex < tranState->envMaps.size; ++mapIndex) {
            auto* map{ &tranState->envMaps[mapIndex] };
            auto* lod{ &map->lod[0] };

            xAxis = Vec2{ lod->width, 0 } * 0.5f;
            yAxis = Vec2{ 0, lod->height } * 0.5f;
            PushCoordinateSystem(renderGroup, mapPos, xAxis, yAxis, Vec4::ONE, lod, nullptr,
                                 nullptr, nullptr, nullptr);
            mapPos += yAxis + Vec2{ 0, 6.0f };
        }
    }
#endif

    EndSim(simRegion, gameState);

    EndTempMemory(simMemory);
    EndTempMemory(renderMemory); // Have to be in this order, not that great in the long run...
    ArenaCheck(&tranState->tranArena);
    ArenaCheck(&gameState->worldArena);

    /// Rendering

    // Funny stuff
#if 0
    PushSaturation(renderGroup, 0.5f + 0.5f * Sin(gameState->time * 2.0f));
#endif

    RenderGroupToOutput(renderGroup, drawBuff, gameState);

    END_TIMED_BLOCK(UpdateAndRender);
}

extern "C" GET_SOUND_SAMPLES(GetSoundSamples) {
    UNUSED_PARAMS(threadContext);

    const GameState* gameState{ static_cast<GameState*>(memory->permanentStorage) };
    OutputSound(gameState, soundBuff);
}
