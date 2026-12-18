#include <iostream>
#include <cmath>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include "raylib.h"
#include "resource_dir.h"

struct Vec2
{   
    float x, y;

    Vec2(float x, float y) : x(x), y(y) {}

    Vec2 operator+(const Vec2& other) const {
        return { x + other.x, y + other.y };
    }

    Vec2 operator-(const Vec2& other) const {
        return { x - other.x, y - other.y };
    }

    Vec2 operator*(float k) const {
        return { x * k, y * k };
    }

    Vec2 operator/(float k) const {
        return { x / k, y / k };
    }

    float length() const {
        return std::sqrt(x * x + y * y);
    }

    Vec2 normalize() const {
        float len = length();
        if (len == 0.0f)
            return { 0.0f, 0.0f };
        return { x / len, y / len };
    }

    float distanceTo(const Vec2& other) const {
        return (*this - other).length();
    }

	float dot(const Vec2& other) const {
		return x * other.x + y * other.y;
	}

    Vec2 vecRotation(float angle) const {
        float rad = angle * DEG2RAD;
        float cosA = cos(rad);
        float sinA = sin(rad);
        return Vec2(x * cosA - y * sinA, x * sinA + y * cosA);
    }
};

void clampPosition(float world_W, float world_H, float target_SIZE, float world_thick, Vec2& targetPos) {
    if (targetPos.x < world_thick + target_SIZE / 2.0f) targetPos.x = world_thick + target_SIZE / 2.0f;
    if (targetPos.y < world_thick + target_SIZE / 2.0f) targetPos.y = world_thick + target_SIZE / 2.0f;
    if (targetPos.x > world_W - world_thick - target_SIZE / 2.0f) targetPos.x = world_W - world_thick - target_SIZE / 2.0f;
    if (targetPos.y > world_H - world_thick - target_SIZE / 2.0f) targetPos.y = world_H - world_thick - target_SIZE / 2.0f;
}

void clampOverlapPosition(float player_SIZE, float enemy_SIZE, Vec2& playerPos, Vec2& enemyPos) {
    if (playerPos.distanceTo(enemyPos) < (player_SIZE / 2.0f + enemy_SIZE / 2.0f)) {
        Vec2 dir = (playerPos - enemyPos).normalize();
        float overlap = (player_SIZE / 2.0f + enemy_SIZE / 2.0f) - playerPos.distanceTo(enemyPos);
        playerPos = playerPos + dir * overlap;
    }
}

bool enemyTurn(float dt,Vec2 startFacingDir, Vec2& enemyfacingDir, float& enemyElapsed, float enemyTurnDuration, float& enemyAngle, float enemyTotalAngle) {
    enemyElapsed += dt;

    float t = (enemyTurnDuration > 0.0f) ? (enemyElapsed / enemyTurnDuration) : 1.0f;
    if (t > 1.0f) t = 1.0f;

    enemyAngle = enemyTotalAngle * t;
    enemyfacingDir = startFacingDir.vecRotation(enemyAngle);

    if (enemyElapsed >= enemyTurnDuration) {
        return true;
    }
    return false;
}

bool enemyMove(Vec2& enemyPos, Vec2& enemyfacingDir, float enemySpeed, float dt, float& walkedDistance, float targetDistance) {
    Vec2 dir = enemyfacingDir.normalize();
	float remainingdist = targetDistance - walkedDistance;
	float step = enemySpeed * dt;
	float realstep = (remainingdist < step) ? remainingdist : step;

	enemyPos = enemyPos + dir * realstep;
	walkedDistance += realstep;

    if (walkedDistance >= targetDistance) {
        walkedDistance = targetDistance;
        return true;
    }
    return false;
}

float getSignedAngleToTargetDeg(const Vec2& currentDir, const Vec2& currentPos, const Vec2& targetPos) {
    Vec2 toTarget = targetPos - currentPos;
    float dist = toTarget.length();

    if (dist <= 0.0001f) {
        return 0.0f;
    }

    Vec2 dirToTarget = toTarget / dist;
    Vec2 forward = currentDir.normalize();

    float dotVal = forward.dot(dirToTarget);
    if (dotVal > 1.0f)  dotVal = 1.0f;
    if (dotVal < -1.0f) dotVal = -1.0f;

    float unsignedAngleDeg = std::acos(dotVal) * RAD2DEG;

    float cross = forward.x * dirToTarget.y - forward.y * dirToTarget.x;

    return (cross < 0.0f) ? -unsignedAngleDeg : unsignedAngleDeg;
}

bool turnTowardTarget(Vec2& currentDir, const Vec2& currentPos, const Vec2& targetPos, float turndegrees, float dt) {
    float angleToTarget = getSignedAngleToTargetDeg(currentDir, currentPos, targetPos);
    float maxTurnThisFrame = turndegrees * dt;
    float clampedAngle = std::clamp(angleToTarget, -maxTurnThisFrame, maxTurnThisFrame);
    Vec2 newDir = currentDir.vecRotation(clampedAngle);
    currentDir = newDir.normalize();
    return std::fabs(angleToTarget) <= maxTurnThisFrame;
}

int main()
{
    const int SCREEN_W = 1500;
    const int SCREEN_H = 900;
    const int WORLD_W = 2000;
    const int WORLD_H = 2000;
    const int WORLD_THICK = 20;
    const int PLAYER_SIZE = 40;
    const int ENEMY_SIZE = 50;

    InitWindow(SCREEN_W, SCREEN_H, "red");
    SetTargetFPS(60);

    Camera2D camera = {};
    camera.offset = Vector2{ SCREEN_W / 2.0f, SCREEN_H / 2.0f };
    camera.rotation = 0.0f;
    camera.zoom = 1.5f;

    Vec2 playerfacingDir(0.0f, 1.0f);
    Vec2 dashDir(0.0f, 0.0f);
	Vec2 lockedFacingDir(0.0f, 0.0f);
    Vec2 playerPos(WORLD_W / 2.0f, WORLD_H / 2.0f);
    float speedPlayer = 300.0f;
    float timer = 0.0f;

    //HP
    float HPPlayer = 100.0f;

    bool isHP70OrLess = false;
    bool isHP50OrLess = false;
    bool isHP30OrLess = false;
    bool isHP10OrLess = false;

    bool playerColorChange = false;
    float timerFlash = 0.0f;
    float timeGetDamageFlash = 0.15f;

    //Sanity
    float sanityPlayer = 100.0f;
    float sanityDecBeingSeen = 2.5f;
    float sanityDecEnemyIsNearby = 1.0f;
    float sanityDecGetDamage = 20.0f;
    float sanityDecKillEnemy = 12.5f;

    //ATK
    float attackReach = 80.0f;
    float attackHalfAngle = 50.0f;
    float attackDamage = 20.0f;
    float ATKTimer = 0.0f;
    float WindupTime = 0.12f;
    float ActiveTime = 0.08f;
    float RecoveryTime = 0.30f;
    float CancelTimeFrame = 0.3f;
    //(SpeedDec)
    float speedP_Windup = 0.3f;
    float speedP_Active = 0.0f;
    float speedP_Recovery = 0.5f;

    //Dash or Speed
    float dashDist = (float)PLAYER_SIZE * 3.0f;
    float dashTimer = 0.0f;
	float DTimerDash = 1000.0f;
    float dashActiveTime = 0.08f;
    float dashIframeTime = 0.15f;
    float dashRecoveryTime = 0.32f;
    float dashSpeed = dashDist / (dashActiveTime + dashIframeTime);
    float speedP_DashDown = 0.25f;// slow down player speed during recovering from dash
    Vec2 playerDashPosOverlay = { 0.0f, 0.0f };

    float DTimer = WindupTime + ActiveTime + RecoveryTime;

    enum class GameState {
        WAIT_FOR_START,
        PLAYING,
        GAME_OVER,
        WIN
    };

    struct Red {
        enum class AttackState {
            IDLE,
            WINDUP,
            ACTIVE,
            RECOVERY
        };

        enum class DefenseState {
            IDLE,
            BLOCKING,
            DODGING,
            IFRAME,
            RECOVERY
        };

    };

    Red::AttackState ATKState = Red::AttackState::IDLE;
    Red::DefenseState DEFState = Red::DefenseState::IDLE;

    struct Enemy {
        struct EnemyState {
            enum class Act {
                IDLE,
                MOVING,
                WINDUP,
                ALERTWINDP,
                ACTIVE,
                RECOVERY,
                RETURN
            };

            enum class M_Part {
                TURN_WALK,
                TO_START_POS,
                DIR_TO_START
            };
        };

        struct Colume {
            EnemyState::M_Part mPart;
            float waitTime; //stopdur
            float targetDist;
            float totalAngle;
        };

        Vec2 position; //1
        Vec2 facingdir; //2
        float speed; //3
        float health; //4
        float Viewingdistance; //5
        float visionHalfAngle; //6
        float AlertedHalfAngle; //7
        float atkHalfAngle; //8
        float atkReach; //9
        float atkDamage; //10
        float turnDegreesPerSecond; //11
        float maxShakeScale; //12
        float forgetPlayertime; //13
        Color baseColor; //14

        bool Alerted = false;
        bool wasHitByPlayer = false;
        bool BeforeAlerted = false;
        float elapsed = 0.0f;
        float currentAngle = 0.0f;
        bool swingHitPlayer = false;
        bool playerSwingHitEnemy = false;

        float ATKTimer = 0.0f;
        float WindupTime = 0.40f;
        float AlertWindupTime = 0.40f;
        float ATKActiveTime = 0.30f;
        float RecoveryTime = 1.00f;
        float forgetTime = 0.0f;

        float stopDur = 0.0f;

        Vec2 StartPos = position;
        Vec2 TurnStartDir = facingdir;
        Vec2 originStartDir = facingdir;
        Vec2 BeforeAlertedDir = { 0.0f, 0.0f };
        float walkedDist = 0.0f;
        float activeTurnDur = 0.0f;
        float activeTotalAngle = 0.0f;
        float activeTargetDist = 0.0f;
        bool HasTurnStartDir = false;
        bool TurnDone = false;

        float shakeScale = 0.0f;
        float shakeTimer = 0.0f;
        float shakeTime = AlertWindupTime + WindupTime;
        float shakeRate = maxShakeScale / shakeTime;

        bool ColorChange = false;
        float timerFlash = 0.0f;

        bool isPlayerInRange = false;
        bool isPlayerInEnemyVision = false;
        bool isPlayerAttackable = false;
        float activeVisionHalfAngle = 0.0f;
        Vec2 VisionEndPos = { 0.0f, 0.0f };
        Vec2 VisionEndPos2 = { 0.0f, 0.0f };
        Vec2 ATKEndPos = { 0.0f, 0.0f };
        Vec2 ATKEndPos2 = { 0.0f, 0.0f };
        Vec2 EndPos = { 0.0f, 0.0f };
        float checkVisionDistance = 0.0f;
        float checkVisionDistance2 = 0.0f;
        float shake = 0.0f;
        Color EnemyColor = baseColor;

        bool SANdecPlayerInRange = false;
        bool SANdecIsPlayerInEnemyVision = false;
        float SANPDistInRange = 165.0f;

        std::vector<Colume> MovePartColume;
        size_t currentRow = 0;

        Enemy::EnemyState::Act Act = Enemy::EnemyState::Act::IDLE;
    };

    std::vector<Enemy> enemies;
    // enemy 1
    enemies.push_back({
        Vec2((WORLD_W / 2.0f) + 120.0f, WORLD_H / 2.0f), //1 position
        Vec2(0.0f, 1.0f), //2 facingdir
        120.0f, //3 speed
        60, //4 health
        330.0f, //5 Viewingdistance
        60.0f, //6 visionHalfAngle
        80.0f, //7 AlertedHalfAngle
        50.0f, //8 attackHalfAngle
        105.0f, //9 attackReach
        15.0f, //10 attackDamage
        75.0f, //11 turnDegreesPerSecond
        3.0f, //12 maxShakeScale
        3.0f, //13 forgetPlayertime
        PURPLE //14 baseColor
    } );

    enemies[0].MovePartColume = {
        // M_Part, waitingTime, targetDist, totalAngle
        { Enemy::EnemyState::M_Part::TURN_WALK, 1.0f, 360.0f, 90.0f },
        { Enemy::EnemyState::M_Part::TURN_WALK, 1.0f, 240.0f, 120.0f },
        { Enemy::EnemyState::M_Part::TURN_WALK, 1.0f, 240.0f, 45.0f },
        { Enemy::EnemyState::M_Part::TO_START_POS, 1.0f, 0.0f /*cal*/, 0.0f /*cal*/ },
        { Enemy::EnemyState::M_Part::DIR_TO_START, 0.0f, 0.0f /*cal*/, 0.0f }
    };

    // enemy 2
    enemies.push_back({
    Vec2((WORLD_W / 2.0f) + 550.0f, WORLD_H / 2.0f), //1 position
    Vec2(0.0f, 1.0f), //2 facingdir
    120.0f, //3 speed
    60, //4 health
    330.0f, //5 Viewingdistance
    60.0f, //6 visionHalfAngle
    80.0f, //7 AlertedHalfAngle
    50.0f, //8 attackHalfAngle
    105.0f, //9 attackReach
    15.0f, //10 attackDamage
    75.0f, //11 turnDegreesPerSecond
    3.0f, //12 maxShakeScale
    3.0f, //13 forgetPlayertime
    BLUE //14 baseColor
        });

    enemies[1].MovePartColume = {
        // M_Part, waitingTime, targetDist, totalAngle
        { Enemy::EnemyState::M_Part::TURN_WALK, 1.0f, 300.0f, -90.0f },
        { Enemy::EnemyState::M_Part::TURN_WALK, 1.0f, 200.0f, -120.0f },
        { Enemy::EnemyState::M_Part::TURN_WALK, 1.0f, 200.0f, -45.0f },
        { Enemy::EnemyState::M_Part::TO_START_POS, 1.0f, 0.0f /*cal*/, 0.0f /*cal*/ },
        { Enemy::EnemyState::M_Part::DIR_TO_START, 0.0f, 0.0f /*cal*/, 0.0f }
    };

    GameState state = GameState::WAIT_FOR_START;

    while (state == GameState::WAIT_FOR_START && !WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(RAYWHITE);
        if (IsKeyPressed(KEY_ENTER)) { state = GameState::PLAYING; }
        DrawText(
            "Welcome to the Red Prototype Game!\n"
			"No win or lose yet: practice fighting the two enemies.\n"
            "***How to Play***\n"
            "WASD - Move\n"
            "J - Attack\n"
            "Space - Dodge (also cancels an attack that hasn't hit yet)\n"
            "Q - Quit\n\n\n"
            "Press Enter to start...",
            40, 120, 40, BLACK);
        EndDrawing();
    }

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        float speedPT = speedPlayer;

        if (HPPlayer <= 70) {
            isHP70OrLess = true;
        }
        else {
            isHP70OrLess = false;
        }
        if (HPPlayer <= 50) {
            isHP50OrLess = true;
        }
        else {
            isHP50OrLess = false;
        }
        if (HPPlayer <= 30) {
            isHP30OrLess = true;
        }
        else {
            isHP30OrLess = false;
        }
        if (HPPlayer <= 10) {
            isHP10OrLess = true;
        }
        else {
            isHP10OrLess = false;
        }

        if (ATKState == Red::AttackState::WINDUP) {
            speedPT *= speedP_Windup;
        }
        else if (ATKState == Red::AttackState::ACTIVE) {
            speedPT *= speedP_Active;
        }
        else if (ATKState == Red::AttackState::RECOVERY) {
            speedPT *= speedP_Recovery;
        }
        if (DEFState == Red::DefenseState::RECOVERY) {
            speedPT = std::min(speedPT, speedPlayer * speedP_DashDown);
        }

        if (state == GameState::PLAYING) {
            timer += dt;

            Vec2 dir(0.0f, 0.0f);

            if (IsKeyDown(KEY_D)) dir.x += 1.0f;
            if (IsKeyDown(KEY_A)) dir.x -= 1.0f;
            if (IsKeyDown(KEY_S)) dir.y += 1.0f;
            if (IsKeyDown(KEY_W)) dir.y -= 1.0f;

            dir = dir.normalize();
            
            if (DEFState != Red::DefenseState::DODGING && DEFState != Red::DefenseState::IFRAME) {
                playerPos = playerPos + dir * speedPT * dt;
            }
                
            if (ATKState == Red::AttackState::IDLE) {
                if (dir.length() > 0.0f) {
                    playerfacingDir = dir;
                }
            }

            if (IsKeyPressed(KEY_J) && ATKState == Red::AttackState::IDLE && DTimer >= WindupTime + ActiveTime + RecoveryTime && DEFState != Red::DefenseState::DODGING && DEFState != Red::DefenseState::IFRAME && DEFState != Red::DefenseState::BLOCKING) {
                ATKState = Red::AttackState::WINDUP;
                ATKTimer = 0.0f;
                DTimer = 0.0f;
                for (Enemy& enm : enemies) {
                    enm.playerSwingHitEnemy = false;
                }
            }

            if (DTimer < WindupTime + ActiveTime + RecoveryTime) {
                DTimer += dt;
            }

            if (ATKState != Red::AttackState::IDLE) {
                ATKTimer += dt;
                bool swingHitAny = false;
                for (const Enemy& enm : enemies) {
                    if (enm.playerSwingHitEnemy) {
                        swingHitAny = true;
                    }
                }

                if (IsKeyPressed(KEY_SPACE) && DTimer <= CancelTimeFrame && !swingHitAny) {
                    ATKState = Red::AttackState::IDLE;
                    ATKTimer = 0.0f;
                }
                else if (ATKState == Red::AttackState::WINDUP) {
                    if (ATKTimer >= WindupTime) {
                        ATKState = Red::AttackState::ACTIVE;
                        ATKTimer = 0.0f;
                    }
                }
                else if (ATKState == Red::AttackState::ACTIVE) {
                    if (ATKTimer >= ActiveTime) {
                        ATKState = Red::AttackState::RECOVERY;
                        ATKTimer = 0.0f;
                    }
                }
                else if (ATKState == Red::AttackState::RECOVERY) {
                    if (ATKTimer >= RecoveryTime) {
                        ATKState = Red::AttackState::IDLE;
                        ATKTimer = 0.0f;
                    }
                }
            }

            if (DTimerDash < dashActiveTime + dashIframeTime + dashRecoveryTime) {
                DTimerDash += dt;
            }
            
            if (IsKeyPressed(KEY_SPACE) && ATKState == Red::AttackState::IDLE && DTimerDash >= dashActiveTime + dashIframeTime + dashRecoveryTime) {
                if (DEFState == Red::DefenseState::IDLE) {
                    lockedFacingDir = playerfacingDir;
                    if (dir.length() > 0.0f) {
                        dashDir = dir;
                    }
                    else {
                        dashDir = playerfacingDir * -1.0f;
                    }
                    DEFState = Red::DefenseState::DODGING;
                    DTimerDash = 0.0f;
                    playerDashPosOverlay = playerPos + dashDir * dashDist;
                    clampPosition(WORLD_W, WORLD_H, PLAYER_SIZE, WORLD_THICK, playerDashPosOverlay);
                }
                
            }
            if (DEFState != Red::DefenseState::IDLE && DEFState != Red::DefenseState::BLOCKING) {
                dashTimer += dt;
                
                if (DEFState == Red::DefenseState::DODGING) {
                    playerPos = playerPos + dashDir * dashSpeed * dt;
                    playerfacingDir = lockedFacingDir;
                    if (dashTimer >= dashActiveTime) {
                        DEFState = Red::DefenseState::IFRAME;
                        dashTimer = 0.0f;
                    }
                }
                else if (DEFState == Red::DefenseState::IFRAME) {
                    playerPos = playerPos + dashDir * dashSpeed * dt;
                    playerfacingDir = lockedFacingDir;
                    if (dashTimer >= dashIframeTime) {
                        DEFState = Red::DefenseState::RECOVERY;
                        dashTimer = 0.0f;
                    }
                }
                else if (DEFState == Red::DefenseState::RECOVERY) {
                    if (dashTimer >= dashRecoveryTime) {
                        DEFState = Red::DefenseState::IDLE;
                        dashTimer = 0.0f;
                    }
                }
            }
        }

        if (IsKeyDown(KEY_Q)) break;

        int enemiesSanDecPlayerInRange = 0;
        int enemiesSanDecIsPlayerInEnemyVision = 0;

        for ( Enemy &enm : enemies ) {
            enm.activeVisionHalfAngle = enm.visionHalfAngle;
            if (enm.Alerted) {
                enm.activeVisionHalfAngle = enm.AlertedHalfAngle;
            }

            enm.isPlayerInRange = playerPos.distanceTo(enm.position) <= enm.Viewingdistance;
            float angleToPlayer = getSignedAngleToTargetDeg(enm.facingdir, enm.position, playerPos);
            float fabsAngleToPlayer = std::fabs(angleToPlayer);
            bool isPlayerInFrontRange = fabsAngleToPlayer <= enm.activeVisionHalfAngle;
            enm.isPlayerInEnemyVision = enm.isPlayerInRange && isPlayerInFrontRange;

            enm.SANdecPlayerInRange = playerPos.distanceTo(enm.position) <= enm.SANPDistInRange;
            enm.SANdecIsPlayerInEnemyVision = enm.SANdecPlayerInRange && isPlayerInFrontRange;

            Vec2 enmDirToPlayer = (playerPos - enm.position);
            float enmDistToPlayer = enmDirToPlayer.length();
            bool isPlayerInATKRange = enmDistToPlayer <= enm.atkReach;
            bool isPlayerInATKFront = fabsAngleToPlayer <= enm.atkHalfAngle;
            enm.isPlayerAttackable = isPlayerInATKRange && isPlayerInATKFront;

            if (enm.health > 0) {
                if (!enm.Alerted) {
                    
                    if (enm.Act == Enemy::EnemyState::Act::RETURN) {
                        Vec2 enmBAPosTarget = enm.BeforeAlertedDir + enm.position;
                        if (turnTowardTarget(enm.facingdir, enm.position, enmBAPosTarget, enm.turnDegreesPerSecond, dt)) {
                            enm.Act = Enemy::EnemyState::Act::IDLE;
                        }
                    }

                    else {
                        enm.BeforeAlerted = false;
                        if (enm.Act == Enemy::EnemyState::Act::IDLE) {
                            enm.stopDur += dt;

                            if (enm.stopDur >= enm.MovePartColume[enm.currentRow].waitTime) {
                                enm.Act = Enemy::EnemyState::Act::MOVING;
                            }

                        }

                        if (enm.Act == Enemy::EnemyState::Act::MOVING) {
                            const Enemy::Colume& enmcurrRow = enm.MovePartColume[enm.currentRow];

                            if (enmcurrRow.mPart == Enemy::EnemyState::M_Part::TURN_WALK) {
                                enm.activeTargetDist = enm.MovePartColume[enm.currentRow].targetDist;
                                enm.activeTotalAngle = enm.MovePartColume[enm.currentRow].totalAngle;
                                enm.activeTurnDur = std::fabs(enm.activeTotalAngle) / enm.turnDegreesPerSecond;
                            }
                            else if (enmcurrRow.mPart == Enemy::EnemyState::M_Part::TO_START_POS) {
                                if (!enm.TurnDone && !enm.HasTurnStartDir) {
                                    enm.activeTotalAngle = getSignedAngleToTargetDeg(enm.facingdir, enm.position, enm.StartPos);

                                    float absAngle = std::fabs(enm.activeTotalAngle);
                                    enm.activeTurnDur = (enm.turnDegreesPerSecond > 0.0f) ? (absAngle / enm.turnDegreesPerSecond) : 0.0f;
                                }
                                if (enm.TurnDone && enm.walkedDist == 0.0f) {
                                    enm.activeTargetDist = enm.position.distanceTo(enm.StartPos);
                                }
                            }
                            else if (enmcurrRow.mPart == Enemy::EnemyState::M_Part::DIR_TO_START) {
                                if (!enm.TurnDone && !enm.HasTurnStartDir) {
                                    enm.activeTotalAngle = getSignedAngleToTargetDeg(enm.facingdir, enm.position, enm.position + enm.originStartDir);

                                    float absAngle = std::fabs(enm.activeTotalAngle);
                                    enm.activeTurnDur = (enm.turnDegreesPerSecond > 0.0f) ? (absAngle / enm.turnDegreesPerSecond) : 0.0f;
                                }
                                if (enm.TurnDone && enm.walkedDist == 0.0f) {
                                    enm.activeTargetDist = enm.position.distanceTo(enm.StartPos);
                                }
                            }

                            if (!enm.TurnDone) {
                                if (!enm.HasTurnStartDir) {
                                    enm.elapsed = 0.0f;
                                    enm.TurnStartDir = enm.facingdir;
                                    enm.HasTurnStartDir = true;
                                }
                                if (enemyTurn(dt, enm.TurnStartDir, enm.facingdir, enm.elapsed, enm.activeTurnDur, enm.currentAngle, enm.activeTotalAngle)) {
                                    enm.TurnDone = true;
                                    enm.walkedDist = 0.0f;
                                }
                            }

                            else {
                                if (enemyMove(enm.position, enm.facingdir, enm.speed, dt, enm.walkedDist, enm.activeTargetDist)) {
                                    if (enmcurrRow.mPart == Enemy::EnemyState::M_Part::TO_START_POS) {
                                        enm.position = enm.StartPos;
                                    }
                                    enm.TurnDone = false;
                                    enm.HasTurnStartDir = false;
                                    enm.walkedDist = 0.0f;
                                    enm.activeTargetDist = 0.0f;
                                    enm.stopDur = 0.0f;
                                    enm.Act = Enemy::EnemyState::Act::IDLE;
                                    enm.currentRow = (enm.currentRow + 1) % enm.MovePartColume.size();
                                }
                            }
                        }
                    }
                }

                else {
                    if (!enm.BeforeAlerted) {
                        enm.BeforeAlertedDir = enm.facingdir;
                        enm.BeforeAlerted = true;
                    }

                    if (enm.Act == Enemy::EnemyState::Act::MOVING || enm.Act == Enemy::EnemyState::Act::RETURN) {
                        enm.Act = Enemy::EnemyState::Act::IDLE;
                    }

                    if (enm.Act == Enemy::EnemyState::Act::IDLE) {
                        turnTowardTarget(enm.facingdir, enm.position, playerPos, enm.turnDegreesPerSecond, dt);
                    }

                    enm.ATKTimer += dt;

                    if (enm.Alerted && enm.isPlayerAttackable && enm.Act == Enemy::EnemyState::Act::IDLE) {
                        enm.Act = Enemy::EnemyState::Act::WINDUP;
                        enm.ATKTimer = 0.0f;
                        enm.swingHitPlayer = false;
                    }

                    if (enm.Act == Enemy::EnemyState::Act::WINDUP) {
                        if (enm.ATKTimer >= enm.WindupTime) {
                            enm.Act = Enemy::EnemyState::Act::ALERTWINDP;
                            enm.ATKTimer = 0.0f;
                        }
                    }
                    else if (enm.Act == Enemy::EnemyState::Act::ALERTWINDP) {
                        if (enm.ATKTimer >= enm.AlertWindupTime) {
                            enm.Act = Enemy::EnemyState::Act::ACTIVE;
                            enm.ATKTimer = 0.0f;
                        }
                    }
                    else if (enm.Act == Enemy::EnemyState::Act::ACTIVE) {
                        if (enm.ATKTimer >= enm.ATKActiveTime) {
                            enm.Act = Enemy::EnemyState::Act::RECOVERY;
                            enm.ATKTimer = 0.0f;
                        }
                    }
                    else if (enm.Act == Enemy::EnemyState::Act::RECOVERY) {
                        if (enm.ATKTimer >= enm.RecoveryTime) {
                            enm.Act = Enemy::EnemyState::Act::IDLE;
                            enm.ATKTimer = 0.0f;
                        }
                    }

                    if (!enm.isPlayerInRange) {
                        enm.forgetTime += dt;
                        if (enm.forgetTime >= enm.forgetPlayertime) {
                            enm.Alerted = false;
                            enm.wasHitByPlayer = false;
                            enm.forgetTime = 0.0f;
                            enm.Act = Enemy::EnemyState::Act::RETURN;
                        }
                    }

                    else {
                        enm.forgetTime = 0.0f;
                    }
                }

                if (enm.wasHitByPlayer || enm.isPlayerInEnemyVision) {
                    enm.Alerted = true;
                }

                if (DEFState != Red::DefenseState::IFRAME && enm.Act == Enemy::EnemyState::Act::ACTIVE && enm.isPlayerAttackable && !enm.swingHitPlayer && HPPlayer > 0) {
                    HPPlayer -= enm.atkDamage;
                    sanityPlayer -= sanityDecGetDamage;
                    enm.swingHitPlayer = true;
                    if (playerColorChange) {
                        timerFlash = 0.0f;
                    }
                    else {
                        playerColorChange = true;
                    }
                }

                clampPosition(WORLD_W, WORLD_H, ENEMY_SIZE, WORLD_THICK, enm.position);
                if ((DEFState != Red::DefenseState::IFRAME && DEFState != Red::DefenseState::DODGING) || playerDashPosOverlay.distanceTo(enm.position) < (PLAYER_SIZE / 2.0f + ENEMY_SIZE / 2.0f)) {
                    clampOverlapPosition(PLAYER_SIZE, ENEMY_SIZE, playerPos, enm.position);
                }

                if (enm.SANdecIsPlayerInEnemyVision) {
                    ++enemiesSanDecIsPlayerInEnemyVision;
                }
				else if (enm.SANdecPlayerInRange) {
                    ++enemiesSanDecPlayerInRange;
				}
            }
        }

        float sumSanityDec = 0.0f;
        float halfSanityDivision = 1.0f;

        for (int i = 0; i < enemiesSanDecIsPlayerInEnemyVision; ++i) {
            sumSanityDec += sanityDecBeingSeen * halfSanityDivision;
            halfSanityDivision *= 0.5f;
        }
        for (int i = 0; i < enemiesSanDecPlayerInRange; ++i) {
            sumSanityDec += sanityDecEnemyIsNearby * halfSanityDivision;
            halfSanityDivision *= 0.5f;
        }

        sanityPlayer -= sumSanityDec * dt;

        clampPosition(WORLD_W, WORLD_H, PLAYER_SIZE, WORLD_THICK, playerPos);
        Color PlayerColor = RED;

        for (Enemy& enm : enemies) {
            Vec2 DirToEnemy = (enm.position - playerPos);
            float distanceToEnemy = DirToEnemy.length() - (ENEMY_SIZE / 2.0f);
            bool isEnemyInRange = distanceToEnemy <= attackReach;
            bool isEnemyInFront = playerfacingDir.dot(DirToEnemy.normalize()) > cos(attackHalfAngle * DEG2RAD);
            bool isEnemyAttackable = isEnemyInRange && isEnemyInFront;

            if (ATKState == Red::AttackState::ACTIVE && isEnemyAttackable && !enm.playerSwingHitEnemy && enm.health > 0) {
                enm.health -= attackDamage;
                enm.playerSwingHitEnemy = true;
                enm.wasHitByPlayer = true;
                if (enm.health <= 0) {
                    sanityPlayer -= sanityDecKillEnemy;
                }
                if (enm.ColorChange) {
                    enm.timerFlash = 0.0f;
                }
                else {
                    enm.ColorChange = true;
                }
            }

            if (enm.health <= 0 && enm.Act != Enemy::EnemyState::Act::IDLE) {
                enm.Act = Enemy::EnemyState::Act::IDLE;
            }

            enm.EndPos = enm.position + enm.facingdir * ENEMY_SIZE / 2.0f;
            enm.VisionEndPos = enm.position + enm.facingdir.vecRotation(enm.activeVisionHalfAngle) * enm.Viewingdistance;
            enm.VisionEndPos2 = enm.position + enm.facingdir.vecRotation(-enm.activeVisionHalfAngle) * enm.Viewingdistance;

            enm.ATKEndPos = enm.position + enm.facingdir.vecRotation(enm.atkHalfAngle) * enm.atkReach;
            enm.ATKEndPos2 = enm.position + enm.facingdir.vecRotation(-enm.atkHalfAngle) * enm.atkReach;

            enm.checkVisionDistance = enm.VisionEndPos.distanceTo(enm.position);
            enm.checkVisionDistance2 = enm.VisionEndPos2.distanceTo(enm.position);

            enm.EnemyColor = enm.baseColor;
            if (enm.Act == Enemy::EnemyState::Act::ALERTWINDP) {
                enm.EnemyColor = RED;
            }

            if (enm.ColorChange) {
                if (enm.timerFlash < timeGetDamageFlash) {
                    enm.EnemyColor = GREEN;
                    enm.timerFlash += dt;
                }
                else {
                    enm.ColorChange = false;
                    enm.timerFlash = 0.0f;
                }
            }

            if (enm.Act == Enemy::EnemyState::Act::WINDUP || enm.Act == Enemy::EnemyState::Act::ALERTWINDP) {
                enm.shakeScale += enm.shakeRate * dt;
                enm.shakeTimer += dt;
            }
            if (enm.Act == Enemy::EnemyState::Act::ACTIVE) {
                enm.shakeScale = 0.0f;
                enm.shakeTimer = 0.0f;
            }
            if (enm.shakeScale > enm.maxShakeScale) {
                enm.shakeScale = enm.maxShakeScale;
            }

            enm.shake = sin(enm.shakeTimer * 60) * enm.shakeScale;
        }

        if (playerColorChange) {
            if (timerFlash < timeGetDamageFlash) {
                PlayerColor = LIGHTGRAY;
                timerFlash += dt;
            }
            else {
                playerColorChange = false;
                timerFlash = 0.0f;
            }
        }

        if (sanityPlayer < 0) {
            sanityPlayer = 0;
        }

        if (HPPlayer <= 0) {
            PlayerColor = DARKGRAY;
        }

        Vec2 playerEndPos = playerPos + playerfacingDir * PLAYER_SIZE / 2.0f;

        camera.target = Vector2{ playerPos.x, playerPos.y };

        BeginDrawing();
        ClearBackground(RAYWHITE);
        if (state == GameState::PLAYING) {
            BeginMode2D(camera);
            DrawRectangleLinesEx(Rectangle{ 0.0f, 0.0f, (float)WORLD_W, (float)WORLD_H }, (float)WORLD_THICK, DARKGRAY);

            // Draw enemies
            for (const Enemy& enm : enemies) {
                if (enm.health > 0) {
                    if (enm.Act == Enemy::EnemyState::Act::WINDUP || enm.Act == Enemy::EnemyState::Act::ALERTWINDP) {
                        DrawRectangle((int)(enm.position.x + enm.shake - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f), ENEMY_SIZE, ENEMY_SIZE, enm.EnemyColor);
                    }
                    else {
                        DrawRectangle((int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f), ENEMY_SIZE, ENEMY_SIZE, enm.EnemyColor);
                    }

                    DrawLineEx(Vector2{ enm.position.x, enm.position.y }, Vector2{ enm.VisionEndPos.x, enm.VisionEndPos.y }, (ENEMY_SIZE / 30.0f), GRAY);
                    DrawLineEx(Vector2{ enm.position.x, enm.position.y }, Vector2{ enm.VisionEndPos2.x, enm.VisionEndPos2.y }, (ENEMY_SIZE / 30.0f), GRAY);
                    if (enm.Act == Enemy::EnemyState::Act::ACTIVE) {
                        DrawLineEx(Vector2{ enm.position.x, enm.position.y }, Vector2{ enm.ATKEndPos.x, enm.ATKEndPos.y }, (ENEMY_SIZE / 30.0f), RED);
                        DrawLineEx(Vector2{ enm.position.x, enm.position.y }, Vector2{ enm.ATKEndPos2.x, enm.ATKEndPos2.y }, (ENEMY_SIZE / 30.0f), RED);
                    }
                    DrawLineEx(Vector2{ enm.position.x, enm.position.y }, Vector2{ enm.EndPos.x, enm.EndPos.y }, (ENEMY_SIZE / 10.0f), BLACK);

                    DrawText(TextFormat("HP: %.0f", enm.health), (int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f - 20), 20, BLACK);
                    DrawText(TextFormat("( %.2f, %.2f )", enm.facingdir.x, enm.facingdir.y), (int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f - 40), 20, BLACK);
                    DrawText(TextFormat("Vision Dist: %.2f, %.2f", enm.checkVisionDistance, enm.checkVisionDistance2), (int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f - 60), 20, BLACK);

                    if (enm.Alerted) {
                        DrawText(TextFormat("Alerted"), (int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f - 80), 20, RED);
                        if (enm.isPlayerInEnemyVision && enm.wasHitByPlayer) {
                            DrawText(TextFormat("Seeing & Attacked"), (int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f - 100), 20, ORANGE);
                        }
                        else if (enm.isPlayerInEnemyVision) {
                            DrawText(TextFormat("Seeing"), (int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f - 100), 20, ORANGE);
                        }
                        else if (enm.wasHitByPlayer) {
                            DrawText(TextFormat("Attacked"), (int)(enm.position.x - (float)ENEMY_SIZE / 2.0f), (int)(enm.position.y - (float)ENEMY_SIZE / 2.0f - 100), 20, ORANGE);
                        }
                    }
                }
            }
            
            // Draw player
            DrawRectangle((int)(playerPos.x - (float)PLAYER_SIZE / 2.0f), (int)(playerPos.y - (float)PLAYER_SIZE / 2.0f), PLAYER_SIZE, PLAYER_SIZE, PlayerColor);
            if (HPPlayer > 0) {
                DrawLineEx(Vector2{ playerPos.x, playerPos.y }, Vector2{ playerEndPos.x, playerEndPos.y }, (PLAYER_SIZE / 10.0f), BLACK);
            }
            DrawText(TextFormat("HP: %.0f", HPPlayer), (int)(playerPos.x - (float)PLAYER_SIZE / 2.0f), (int)(playerPos.y - (float)PLAYER_SIZE / 2.0f - 20), 20, BLACK);
            DrawText(TextFormat("Sanity: %.0f", sanityPlayer), (int)(playerPos.x - (float)PLAYER_SIZE / 2.0f), (int)(playerPos.y - (float)PLAYER_SIZE / 2.0f - 40), 20, BLACK);

            if (DEFState == Red::DefenseState::DODGING) {
                DrawText(TextFormat("Dashing"), (int)(playerPos.x - (float)PLAYER_SIZE / 2.0f), (int)(playerPos.y - (float)PLAYER_SIZE / 2.0f - 60), 20, BLUE);
            }
            else if (DEFState == Red::DefenseState::IFRAME) {
                DrawText(TextFormat("I-Frame"), (int)(playerPos.x - (float)PLAYER_SIZE / 2.0f), (int)(playerPos.y - (float)PLAYER_SIZE / 2.0f - 60), 20, BLUE);
            }
            else if (DEFState == Red::DefenseState::RECOVERY) {
                DrawText(TextFormat("Recovery"), (int)(playerPos.x - (float)PLAYER_SIZE / 2.0f), (int)(playerPos.y - (float)PLAYER_SIZE / 2.0f - 60), 20, BLUE);
            }

            EndMode2D();
            
        }

        else if (state == GameState::GAME_OVER) {
            DrawText("*** GAME OVER ***\n", 40, 40, 60, BLACK); //------
        }
 
        else if (state == GameState::WIN) {
            DrawText("\n*** YOU WIN! ***\n", 40, 40, 60, BLACK); //-------
        }

        EndDrawing();
    }

    CloseWindow();
}
