#include "main.h"
#include "natives.h"
#include "types.h"

#include <cmath>
#include <queue>

namespace
{
    constexpr int TOGGLE_KEY = VK_F9;
    constexpr int FIRE_COOLDOWN_MS = 150;
    constexpr float LAUNCH_SPEED = 85.0f;
    constexpr float SPAWN_DISTANCE = 4.5f;
    constexpr size_t MAX_ACTIVE_BIKES = 20;
    constexpr float DEG_TO_RAD = 0.017453292519943295f;

    const char* DIRTBIKE_MODELS[] = { "manchez2", "bf400", "sanchez2" };

    bool g_enabled = true;
    int g_lastFireTime = 0;
    std::queue<Vehicle> g_spawnedBikes;

    void ShowNotification(const char* text)
    {
        UI::_SET_NOTIFICATION_TEXT_ENTRY("STRING");
        UI::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(const_cast<char*>(text));
        UI::_DRAW_NOTIFICATION(FALSE, FALSE);
    }

    Vector3 RotationToDirection(const Vector3& rot)
    {
        float rx = rot.x * DEG_TO_RAD;
        float rz = rot.z * DEG_TO_RAD;
        float cosX = std::fabs(std::cos(rx));

        Vector3 dir;
        dir.x = -std::sin(rz) * cosX;
        dir.y = std::cos(rz) * cosX;
        dir.z = std::sin(rx);
        return dir;
    }

    void LaunchDirtbike(Ped playerPed)
    {
        Vector3 camRot = CAM::GET_GAMEPLAY_CAM_ROT(2);
        Vector3 dir = RotationToDirection(camRot);

        Vector3 playerPos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE);
        float spawnX = playerPos.x + dir.x * SPAWN_DISTANCE;
        float spawnY = playerPos.y + dir.y * SPAWN_DISTANCE;
        float spawnZ = playerPos.z + 0.85f + dir.z * SPAWN_DISTANCE;

        for (const char* modelName : DIRTBIKE_MODELS)
        {
            Hash model = GAMEPLAY::GET_HASH_KEY(const_cast<char*>(modelName));
            if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_VALID(model))
            {
                continue;
            }

            STREAMING::REQUEST_MODEL(model);
            int attempts = 0;
            while (!STREAMING::HAS_MODEL_LOADED(model) && attempts < 25)
            {
                WAIT(0);
                attempts++;
            }

            if (!STREAMING::HAS_MODEL_LOADED(model))
            {
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
                continue;
            }

            Vehicle bike = VEHICLE::CREATE_VEHICLE(model, spawnX, spawnY, spawnZ, camRot.z, TRUE, FALSE);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);

            if (ENTITY::DOES_ENTITY_EXIST(bike))
            {
                ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(bike, playerPed, TRUE);
                ENTITY::SET_ENTITY_ROTATION(bike, camRot.x, camRot.y, camRot.z, 2, TRUE);
                ENTITY::SET_ENTITY_VELOCITY(bike, dir.x * LAUNCH_SPEED, dir.y * LAUNCH_SPEED, dir.z * LAUNCH_SPEED);
                VEHICLE::SET_VEHICLE_ENGINE_ON(bike, TRUE, TRUE, FALSE);

                g_spawnedBikes.push(bike);
                while (g_spawnedBikes.size() > MAX_ACTIVE_BIKES)
                {
                    Vehicle oldest = g_spawnedBikes.front();
                    g_spawnedBikes.pop();
                    if (ENTITY::DOES_ENTITY_EXIST(oldest))
                    {
                        VEHICLE::DELETE_VEHICLE(&oldest);
                    }
                }
                return;
            }
        }
    }
}

void OnKeyboardMessage(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow)
{
    if (key == TOGGLE_KEY && !wasDownBefore && !isUpNow)
    {
        g_enabled = !g_enabled;
        ShowNotification(g_enabled ? "~b~SMG Dirtbike Cannon~s~: ~g~ON" : "~b~SMG Dirtbike Cannon~s~: ~r~OFF");
    }
}

void ScriptMain()
{
    ShowNotification("~b~SMG Dirtbike Cannon~s~ loaded! Press ~y~F9~s~ to toggle.");
    Hash smgGroup = GAMEPLAY::GET_HASH_KEY("GROUP_SMG");

    while (true)
    {
        if (g_enabled)
        {
            Ped playerPed = PLAYER::PLAYER_PED_ID();
            if (ENTITY::DOES_ENTITY_EXIST(playerPed) && !ENTITY::IS_ENTITY_DEAD(playerPed))
            {
                Hash weaponHash = 0;
                if (WEAPON::GET_CURRENT_PED_WEAPON(playerPed, &weaponHash, TRUE))
                {
                    if (WEAPON::GET_WEAPONTYPE_GROUP(weaponHash) == smgGroup && PED::IS_PED_SHOOTING(playerPed))
                    {
                        int now = GAMEPLAY::GET_GAME_TIMER();
                        if (now - g_lastFireTime >= FIRE_COOLDOWN_MS)
                        {
                            g_lastFireTime = now;
                            LaunchDirtbike(playerPed);
                        }
                    }
                }
            }
        }
        WAIT(0);
    }
}
