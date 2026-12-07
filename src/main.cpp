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

Vec2 facingDir (Vec2& direction, Vec2& position, float speed, float dt, Vec2& facingdir) {
    direction = direction.length() > 0.0f ? direction.normalize() : direction;
    position = position + direction * speed * dt;
    if (direction.length() > 0.0f) {
        facingdir = direction;
    }
    return facingdir;
}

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

    Vec2 playerfacingDir(0.0f, 1.0f);
    Vec2 playerPos(WORLD_W / 2.0f, WORLD_H / 2.0f);
    float HPPlayer = 100.0f;
    float speedPlayer = 300.0f;
	float DashSpeed = 600.0f;
	float attackReach = 80.0f;
	float attackHalfAngle = 50.0f;
	float attackDamage = 20.0f;

    Camera2D camera = {};
    camera.offset = Vector2{ SCREEN_W / 2.0f, SCREEN_H / 2.0f };
    camera.rotation = 0.0f;
    camera.zoom = 1.5f;

    float timer = 0.0f;
	float NTimer = 0.0f;
	float ATKTimer = 0.0f;

	float WindupTime = 0.12f;
	float ActiveTime = 0.08f;
	float RecoveryTime = 0.30f;
	float CancelTimeFrame = 0.3f;
    
	float speedP_Windup = speedPlayer * 0.3f;
	float speedP_Active = 0.0f;
	float speedP_Recovery = speedPlayer * 0.5f;

	float DTimer = WindupTime + ActiveTime + RecoveryTime;

	bool playerSwingHitEnemy = false;

	enum class NotifTimer {
		IDLE,
		ACTIVE
	};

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
			DODGING
		};

	};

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

            enum class Move {
                P,
                P2,
                P3,
                P4,
                P5
            };

            enum class Stop {
                STOP_P,
                STOP_P2,
                STOP_P3,
                STOP_P4
            };
        };

		Vec2 position; //1
		Vec2 facingdir; //2
		Vec2 direction; //3
		float speed; //4
		float health; //5
		float Viewingdistance; //6
        float visionHalfAngle; //7
		float AlertedHalfAngle; //8
        float atkHalfAngle; //9
        float atkReach; //10
        float atkDamage; //11
        float forgetPlayertime; //12
        float stopDurP; //13
        float stopDurP2; //14
        float stopDurP3; //15
        float stopDurP4; //16
        float targetDistP; //17
        float targetDistP2; //18
        float targetDistP3; //19
        float turnDegreesPerSecond; //20
        float totalAngleP; //21
        float totalAngleP2; //22
        float totalAngleP3; //23
        float maxShakeScale; //24

		bool Alerted = false;
		bool wasHitByPlayer = false;
        bool BeforeAlerted = false;
		float elapsed = 0.0f;
		float currentAngle = 0.0f;
        bool swingHitPlayer = false;

        float ATKTimer = 0.0f;
        float WindupTime = 0.40f;
        float AlertWindupTime = 0.40f;
        float ATKActiveTime = 0.30f;
        float RecoveryTime = 1.00f;
        float forgetTime = 0.0f;

        float stopDur = 0.0f;

        float turnDurP = totalAngleP / turnDegreesPerSecond;
        float turnDurP2 = totalAngleP2 / turnDegreesPerSecond;
        float turnDurP3 = totalAngleP3 / turnDegreesPerSecond;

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

        Enemy::EnemyState::Act Act = Enemy::EnemyState::Act::IDLE;
        Enemy::EnemyState::Move Move = Enemy::EnemyState::Move::P;
	};

    Enemy enemy1 = {
        Vec2((WORLD_W / 2.0f) + 120.0f, WORLD_H / 2.0f), //1 position
		Vec2(0.0f, 1.0f), //2 facingdir
		Vec2(0.0f, 1.0f), //3 direction
		120.0f, //4 speed
		60, //5 health
		330.0f, //6 Viewingdistance
        60.0f, //7 visionHalfAngle
        80.0f, //8 AlertedHalfAngle
        50.0f, //9 attackHalfAngle
        105.0f, //10 attackReach
        15.0f, //11 attackDamage
		3.0f, //12 forgetPlayertime
        1.0f, //13 stopDurP
        1.0f, //14 stopDurP2
        1.0f, //15 stopDurP3
        1.0f, //16 stopDurP4
        360.0f,//17 targetDistP
        240.0f, //18 targetDistP2
        240.0f,  //19 targetDistP3
        75.0f, //20 turnDegreesPerSecond
        90.0f, //21 totalAngleP
        120.0f, //22 totalAngleP2
        45.0f, //23 totalAngleP3
        3.0f //24 maxShakeScale
    };

	Red::AttackState ATKState = Red::AttackState::IDLE;
	Red::DefenseState DEFState = Red::DefenseState::BLOCKING;

    NotifTimer notiTimer = NotifTimer::IDLE;
    GameState state = GameState::WAIT_FOR_START;

    while (state == GameState::WAIT_FOR_START && !WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(RAYWHITE);
        if (IsKeyPressed(KEY_ENTER)) { state = GameState::PLAYING; }
        DrawText("Welcome to the Red Prototype Game!\n"
			"????????.\n" //-----
            "***How to Play***\n"
            "Controls: ???\n" //-----
            "Player starts at the center of the world.\n", 40, 120, 20, BLACK);
        DrawText("Press Enter to start...", 40, 300, 20, BLACK);
        EndDrawing();
    }

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        float speedPT = speedPlayer;

        if (state == GameState::PLAYING) {
            timer += dt;

			if (ATKState == Red::AttackState::WINDUP) {
				speedPT = speedP_Windup;
			}
			else if (ATKState == Red::AttackState::ACTIVE) {
				speedPT = speedP_Active;
			}
			else if (ATKState == Red::AttackState::RECOVERY) {
				speedPT = speedP_Recovery;
			}

            Vec2 dir(0.0f, 0.0f);

                if (IsKeyDown(KEY_D)) dir.x += 1.0f;
                if (IsKeyDown(KEY_A)) dir.x -= 1.0f;
                if (IsKeyDown(KEY_S)) dir.y += 1.0f;
                if (IsKeyDown(KEY_W)) dir.y -= 1.0f;

                dir = dir.normalize();
                playerPos = playerPos + dir * speedPT * dt;

            if (ATKState == Red::AttackState::IDLE) {
				if (dir.length() > 0.0f) {
					playerfacingDir = dir;
				}
			}

            if (IsKeyPressed(KEY_J) && ATKState == Red::AttackState::IDLE && DTimer >= WindupTime + ActiveTime + RecoveryTime) {
                ATKState = Red::AttackState::WINDUP;
                ATKTimer = 0.0f;
                DTimer = 0.0f;
				playerSwingHitEnemy = false;
            }

            if (DTimer < WindupTime + ActiveTime + RecoveryTime) {
                DTimer += dt;
            }

            if (ATKState != Red::AttackState::IDLE) {
				ATKTimer += dt;

                if (IsKeyPressed(KEY_SPACE) && DTimer <= CancelTimeFrame) {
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

            if (IsKeyPressed(KEY_SPACE) && ATKState == Red::AttackState::IDLE) {
                playerPos = playerPos + dir * DashSpeed * dt;
                ATKState = Red::AttackState::IDLE;
                ATKTimer = 0.0f;
            }

        }

        if (IsKeyDown(KEY_Q)) break;

        float enemy1visionHalfAngle = enemy1.visionHalfAngle;
        if (enemy1.Alerted) {
            enemy1visionHalfAngle = enemy1.AlertedHalfAngle;
        }

        bool isPlayerInRange = playerPos.distanceTo(enemy1.position) <= enemy1.Viewingdistance;
        float angleToPlayer = getSignedAngleToTargetDeg(enemy1.facingdir, enemy1.position, playerPos);
        float fabsAngleToPlayer = std::fabs(angleToPlayer);
        bool isPlayerInFrontRange = fabsAngleToPlayer <= enemy1visionHalfAngle;
        bool isPlayerInEnemyVision = isPlayerInRange && isPlayerInFrontRange;

        Vec2 enemy1DirToPlayer = (playerPos - enemy1.position);
        float enemy1DistToPlayer = enemy1DirToPlayer.length();
        bool isPlayerInATKRange = enemy1DistToPlayer <= enemy1.atkReach;
        bool isPlayerInATKFront = fabsAngleToPlayer <= enemy1.atkHalfAngle;
        bool isPlayerAttackable = isPlayerInATKRange && isPlayerInATKFront;

        if (enemy1.health > 0) {
            if (!enemy1.Alerted) {
                if (enemy1.Act == Enemy::EnemyState::Act::RETURN) {
                    Vec2 enemy1BAPosTarget = enemy1.BeforeAlertedDir + enemy1.position;
                    if (turnTowardTarget(enemy1.facingdir, enemy1.position, enemy1BAPosTarget, enemy1.turnDegreesPerSecond, dt)) {
                        enemy1.Act = Enemy::EnemyState::Act::IDLE;
                    }
                }

                else {
                    enemy1.BeforeAlerted = false;
                    if (enemy1.Act == Enemy::EnemyState::Act::IDLE) {
                        enemy1.stopDur += dt;
                        if (enemy1.stopDur >= enemy1.stopDurP && enemy1.Move == Enemy::EnemyState::Move::P) {
                            enemy1.Act = Enemy::EnemyState::Act::MOVING;
                        }
                        else if (enemy1.stopDur >= enemy1.stopDurP2 && enemy1.Move == Enemy::EnemyState::Move::P2) {
                            enemy1.Act = Enemy::EnemyState::Act::MOVING;
                        }
                        else if (enemy1.stopDur >= enemy1.stopDurP3 && enemy1.Move == Enemy::EnemyState::Move::P3) {
                            enemy1.Act = Enemy::EnemyState::Act::MOVING;
                        }
                        else if (enemy1.stopDur >= enemy1.stopDurP4 && enemy1.Move == Enemy::EnemyState::Move::P4) {
                            enemy1.Act = Enemy::EnemyState::Act::MOVING;
                        }
                        else if (enemy1.stopDur >= 0.0f && enemy1.Move == Enemy::EnemyState::Move::P5) {
                            enemy1.Act = Enemy::EnemyState::Act::MOVING;
                        }

                    }

                    if (enemy1.Act == Enemy::EnemyState::Act::MOVING) {
                        Enemy::EnemyState::Move nextMoveState = Enemy::EnemyState::Move::P2;

                        if (enemy1.Move == Enemy::EnemyState::Move::P) {
                            enemy1.activeTargetDist = enemy1.targetDistP;
                            enemy1.activeTurnDur = enemy1.turnDurP;
                            enemy1.activeTotalAngle = enemy1.totalAngleP;
                            nextMoveState = Enemy::EnemyState::Move::P2;
                        }
                        else if (enemy1.Move == Enemy::EnemyState::Move::P2) {
                            enemy1.activeTargetDist = enemy1.targetDistP2;
                            enemy1.activeTurnDur = enemy1.turnDurP2;
                            enemy1.activeTotalAngle = enemy1.totalAngleP2;
                            nextMoveState = Enemy::EnemyState::Move::P3;
                        }
                        else if (enemy1.Move == Enemy::EnemyState::Move::P3) {
                            enemy1.activeTargetDist = enemy1.targetDistP3;
                            enemy1.activeTurnDur = enemy1.turnDurP3;
                            enemy1.activeTotalAngle = enemy1.totalAngleP3;
                            nextMoveState = Enemy::EnemyState::Move::P4;
                        }
                        else if (enemy1.Move == Enemy::EnemyState::Move::P4) {
                            nextMoveState = Enemy::EnemyState::Move::P5;
                            if (!enemy1.TurnDone && !enemy1.HasTurnStartDir) {
                                enemy1.activeTotalAngle = getSignedAngleToTargetDeg(enemy1.facingdir, enemy1.position, enemy1.StartPos);

                                float absAngle = std::fabs(enemy1.activeTotalAngle);
                                enemy1.activeTurnDur = (enemy1.turnDegreesPerSecond > 0.0f) ? (absAngle / enemy1.turnDegreesPerSecond) : 0.0f;
                            }
                            if (enemy1.TurnDone && enemy1.walkedDist == 0.0f) {
                                enemy1.activeTargetDist = enemy1.position.distanceTo(enemy1.StartPos);
                            }
                        }
                        else if (enemy1.Move == Enemy::EnemyState::Move::P5) {
                            nextMoveState = Enemy::EnemyState::Move::P;
                            if (!enemy1.TurnDone && !enemy1.HasTurnStartDir) {
                                enemy1.activeTotalAngle = getSignedAngleToTargetDeg(enemy1.facingdir, enemy1.position, enemy1.position + enemy1.originStartDir);

                                float absAngle = std::fabs(enemy1.activeTotalAngle);
                                enemy1.activeTurnDur = (enemy1.turnDegreesPerSecond > 0.0f) ? (absAngle / enemy1.turnDegreesPerSecond) : 0.0f;
                            }
                            if (enemy1.TurnDone && enemy1.walkedDist == 0.0f) {
                                enemy1.activeTargetDist = enemy1.position.distanceTo(enemy1.StartPos);
                            }
                        }

                        if (!enemy1.TurnDone) {
                            if (!enemy1.HasTurnStartDir) {
                                enemy1.elapsed = 0.0f;
                                enemy1.TurnStartDir = enemy1.facingdir;
                                enemy1.HasTurnStartDir = true;
                            }
                            if (enemyTurn(dt, enemy1.TurnStartDir, enemy1.facingdir, enemy1.elapsed, enemy1.activeTurnDur, enemy1.currentAngle, enemy1.activeTotalAngle)) {
                                enemy1.TurnDone = true;
                                enemy1.walkedDist = 0.0f;
                            }
                        }

                        else {
                            if (enemyMove(enemy1.position, enemy1.facingdir, enemy1.speed, dt, enemy1.walkedDist, enemy1.activeTargetDist)) {
                                if (enemy1.Move == Enemy::EnemyState::Move::P4) {
                                    enemy1.position = enemy1.StartPos;
                                }
                                enemy1.TurnDone = false;
                                enemy1.HasTurnStartDir = false;
                                enemy1.walkedDist = 0.0f;
                                enemy1.activeTargetDist = 0.0f;
                                enemy1.stopDur = 0.0f;
                                enemy1.Act = Enemy::EnemyState::Act::IDLE;
                                enemy1.Move = nextMoveState;
                            }
                        }
                    }
                }
            }

            else {
                if (!enemy1.BeforeAlerted) {
                    enemy1.BeforeAlertedDir = enemy1.facingdir;
                    enemy1.BeforeAlerted = true;
                }

                if (enemy1.Act == Enemy::EnemyState::Act::MOVING || enemy1.Act == Enemy::EnemyState::Act::RETURN) {
                    enemy1.Act = Enemy::EnemyState::Act::IDLE;
                }

                if (enemy1.Act == Enemy::EnemyState::Act::IDLE) {
                    turnTowardTarget(enemy1.facingdir, enemy1.position, playerPos, enemy1.turnDegreesPerSecond, dt);
                }

                enemy1.ATKTimer += dt;

                if (enemy1.Alerted && isPlayerAttackable && enemy1.Act == Enemy::EnemyState::Act::IDLE) {
                    enemy1.Act = Enemy::EnemyState::Act::WINDUP;
                    enemy1.ATKTimer = 0.0f;
                    enemy1.swingHitPlayer = false;
                }

                if (enemy1.Act == Enemy::EnemyState::Act::WINDUP) {
                    if (enemy1.ATKTimer >= enemy1.WindupTime) {
                        enemy1.Act = Enemy::EnemyState::Act::ALERTWINDP;
                        enemy1.ATKTimer = 0.0f;
                    }
                }
                else if (enemy1.Act == Enemy::EnemyState::Act::ALERTWINDP) {
                    if (enemy1.ATKTimer >= enemy1.AlertWindupTime) {
                        enemy1.Act = Enemy::EnemyState::Act::ACTIVE;
                        enemy1.ATKTimer = 0.0f;
                    }
                }
                else if (enemy1.Act == Enemy::EnemyState::Act::ACTIVE) {
                    if (enemy1.ATKTimer >= enemy1.ATKActiveTime) {
                        enemy1.Act = Enemy::EnemyState::Act::RECOVERY;
                        enemy1.ATKTimer = 0.0f;
                    }
                }
                else if (enemy1.Act == Enemy::EnemyState::Act::RECOVERY) {
                    if (enemy1.ATKTimer >= enemy1.RecoveryTime) {
                        enemy1.Act = Enemy::EnemyState::Act::IDLE;
                        enemy1.ATKTimer = 0.0f;
                    }
                }

                if (!isPlayerInRange) {
                    enemy1.forgetTime += dt;
                    if (enemy1.forgetTime >= enemy1.forgetPlayertime) {
                        enemy1.Alerted = false;
                        enemy1.wasHitByPlayer = false;
                        enemy1.forgetTime = 0.0f;
                        enemy1.Act = Enemy::EnemyState::Act::RETURN;
                    }
                }

                else {
                    enemy1.forgetTime = 0.0f;
                }
            }

            if (enemy1.wasHitByPlayer || isPlayerInEnemyVision) {
                enemy1.Alerted = true;
            }

            if (enemy1.Act == Enemy::EnemyState::Act::ACTIVE && isPlayerAttackable && !enemy1.swingHitPlayer && HPPlayer > 0) {
                HPPlayer -= enemy1.atkDamage;
                enemy1.swingHitPlayer = true;
            }

            clampPosition(WORLD_W, WORLD_H, ENEMY_SIZE, WORLD_THICK, enemy1.position);
            clampOverlapPosition(PLAYER_SIZE, ENEMY_SIZE, playerPos, enemy1.position);
        }

        clampPosition(WORLD_W, WORLD_H, PLAYER_SIZE, WORLD_THICK, playerPos);

        Vec2 DirToEnemy = (enemy1.position - playerPos);
        float distanceToEnemy = DirToEnemy.length() - (ENEMY_SIZE / 2.0f);
        bool isEnemyInRange = distanceToEnemy <= attackReach;
        bool isEnemyInFront = playerfacingDir.dot(DirToEnemy.normalize()) > cos(attackHalfAngle * DEG2RAD);
        bool isEnemyAttackable = isEnemyInRange && isEnemyInFront;

        if (ATKState == Red::AttackState::ACTIVE && isEnemyAttackable && !playerSwingHitEnemy && enemy1.health > 0) {
            enemy1.health -= attackDamage;
            playerSwingHitEnemy = true;
            enemy1.wasHitByPlayer = true;
        }

        if (enemy1.health <= 0 && enemy1.Act != Enemy::EnemyState::Act::IDLE) {
            enemy1.Act = Enemy::EnemyState::Act::IDLE;
        }

        camera.target = Vector2{ playerPos.x, playerPos.y };

        Vec2 playerEndPos = playerPos + playerfacingDir * PLAYER_SIZE / 2.0f;
        Vec2 enemy1EndPos = enemy1.position + enemy1.facingdir * ENEMY_SIZE / 2.0f;
        Vec2 enemy1VisionEndPos = enemy1.position + enemy1.facingdir.vecRotation(enemy1visionHalfAngle) * enemy1.Viewingdistance;
        Vec2 enemy1VisionEndPos2 = enemy1.position + enemy1.facingdir.vecRotation(-enemy1visionHalfAngle) * enemy1.Viewingdistance;

        Vec2 enemy1ATKEndPos = enemy1.position + enemy1.facingdir.vecRotation(enemy1.atkHalfAngle) * enemy1.atkReach;
        Vec2 enemy1ATKEndPos2 = enemy1.position + enemy1.facingdir.vecRotation(-enemy1.atkHalfAngle) * enemy1.atkReach;

        float checkVisionDistance = enemy1VisionEndPos.distanceTo(enemy1.position);
        float checkVisionDistance2 = enemy1VisionEndPos2.distanceTo(enemy1.position);

        Color EnemyColor = PURPLE;
        if (enemy1.Act == Enemy::EnemyState::Act::ALERTWINDP) {
            EnemyColor = RED;
        }
        if (ATKState == Red::AttackState::ACTIVE && isEnemyAttackable) {
            EnemyColor = GREEN;
        }

        Color PlayerColor = RED;
        if (enemy1.Act == Enemy::EnemyState::Act::ACTIVE && isPlayerAttackable) {
            PlayerColor = LIGHTGRAY;
        }
        if (HPPlayer <= 0) {
            PlayerColor = DARKGRAY;
        }

        if (enemy1.Act == Enemy::EnemyState::Act::WINDUP || enemy1.Act == Enemy::EnemyState::Act::ALERTWINDP) {
            enemy1.shakeScale += enemy1.shakeRate * dt;
            enemy1.shakeTimer += dt;
        }
        if (enemy1.Act == Enemy::EnemyState::Act::ACTIVE) {
            enemy1.shakeScale = 0.0f;
            enemy1.shakeTimer = 0.0f;
        }
        if (enemy1.shakeScale > enemy1.maxShakeScale) {
            enemy1.shakeScale = enemy1.maxShakeScale;
        }

        float enemy1Shake = sin(enemy1.shakeTimer * 60) * enemy1.shakeScale;

        BeginDrawing();
        ClearBackground(RAYWHITE);
        if (state == GameState::PLAYING) {
            BeginMode2D(camera);
            DrawRectangleLinesEx(Rectangle{ 0.0f, 0.0f, (float)WORLD_W, (float)WORLD_H }, (float)WORLD_THICK, DARKGRAY);


            if (enemy1.health > 0) {
                if (enemy1.Act == Enemy::EnemyState::Act::WINDUP || enemy1.Act == Enemy::EnemyState::Act::ALERTWINDP) {
                    DrawRectangle((int)enemy1.position.x + enemy1Shake - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f, ENEMY_SIZE, ENEMY_SIZE, EnemyColor);
                }
                else {
                    DrawRectangle((int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f, ENEMY_SIZE, ENEMY_SIZE, EnemyColor);
                }

                DrawLineEx(Vector2{ enemy1.position.x, enemy1.position.y }, Vector2{ enemy1VisionEndPos.x, enemy1VisionEndPos.y }, (ENEMY_SIZE / 30.0f), GRAY);
                DrawLineEx(Vector2{ enemy1.position.x, enemy1.position.y }, Vector2{ enemy1VisionEndPos2.x, enemy1VisionEndPos2.y }, (ENEMY_SIZE / 30.0f), GRAY);
                if (enemy1.Act == Enemy::EnemyState::Act::ACTIVE) {
                    DrawLineEx(Vector2{ enemy1.position.x, enemy1.position.y }, Vector2{ enemy1ATKEndPos.x, enemy1ATKEndPos.y }, (ENEMY_SIZE / 30.0f), RED);
                    DrawLineEx(Vector2{ enemy1.position.x, enemy1.position.y }, Vector2{ enemy1ATKEndPos2.x, enemy1ATKEndPos2.y }, (ENEMY_SIZE / 30.0f), RED);
                }
				DrawLineEx(Vector2{ enemy1.position.x, enemy1.position.y }, Vector2{ enemy1EndPos.x, enemy1EndPos.y }, (ENEMY_SIZE / 10.0f), BLACK);

                DrawText(TextFormat("HP: %.0f", enemy1.health), (int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f - 20, 20, BLACK);
                DrawText(TextFormat("( %.2f, %.2f )", enemy1.facingdir.x, enemy1.facingdir.y), (int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f - 40, 20, BLACK);
                DrawText(TextFormat("Vision Dist: %.2f, %.2f", checkVisionDistance, checkVisionDistance2), (int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f - 60, 20, BLACK);

				if (enemy1.Alerted) {
					DrawText(TextFormat("Alerted"), (int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f - 80, 20, RED);
                    if (isPlayerInEnemyVision && enemy1.wasHitByPlayer) {
                        DrawText(TextFormat("Seeing & Attacked"), (int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f - 100, 20, ORANGE);
                    }
                    else if (isPlayerInEnemyVision) {
                        DrawText(TextFormat("Seeing"), (int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f - 100, 20, ORANGE);
                    }
                    else if (enemy1.wasHitByPlayer) {
                        DrawText(TextFormat("Attacked"), (int)enemy1.position.x - ENEMY_SIZE / 2.0f, (int)enemy1.position.y - ENEMY_SIZE / 2.0f - 100, 20, ORANGE);
                    }
				}
            }

            DrawRectangle((int)playerPos.x - PLAYER_SIZE / 2.0f, (int)playerPos.y - PLAYER_SIZE / 2.0f, PLAYER_SIZE, PLAYER_SIZE, PlayerColor);
            if (HPPlayer > 0) {
                DrawLineEx(Vector2{ playerPos.x, playerPos.y }, Vector2{ playerEndPos.x, playerEndPos.y }, (PLAYER_SIZE / 10.0f), BLACK);
            }
			DrawText(TextFormat("HP: %.0f", HPPlayer), (int)playerPos.x - PLAYER_SIZE / 2.0f, (int)playerPos.y - PLAYER_SIZE / 2.0f - 20, 20, BLACK);
            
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
