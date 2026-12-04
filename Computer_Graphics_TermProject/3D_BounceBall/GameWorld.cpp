#include "Network.h"
#include "GameWorld.h"
#include <iostream>
#include <windows.h>
#include <mmsystem.h>
#include <string>
#include <cctype>
#include "stb_image.h"
#include "MapData.h"
#pragma comment(lib, "winmm.lib")

extern CRITICAL_SECTION g_csNet;
extern int g_startCountdown;

GameWorld::GameWorld(GLuint shaderID)
	: shaderProgramID_(shaderID)
	, gameState_(GameState::TITLE)
	, gameStarted_(false)
	, score_(0)
	, titleTextureID_(0)
	, endingTextureID_(0)
	, collectedStars_(0)
	, totalStars_(0)
	, spawnPoint_(0.0f, 2.0f, 0.0f)  // 초기 스폰 위치
	, activateGravity_(true)
{
}


GameWorld::~GameWorld()
{
	cleanup();
	// 타이틀 텍스처 정리
	if (titleTextureID_ != 0) {
		glDeleteTextures(1, &titleTextureID_);
	}

	if (endingTextureID_ != 0) {
		glDeleteTextures(1, &endingTextureID_);
	}
}

bool GameWorld::loadTitleTexture(const char* filepath)
{
	int width, height, channels;
	unsigned char* data = stbi_load(filepath, &width, &height, &channels, 0);

	if (!data) {
		std::cerr << "Failed to load title image: " << filepath << std::endl;
		return false;
	}

	std::cout << "Title texture loaded: " << filepath
		<< " (" << width << "x" << height << ", " << channels << " channels)" << std::endl;

	glGenTextures(1, &titleTextureID_);
	glBindTexture(GL_TEXTURE_2D, titleTextureID_);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	GLenum format = (channels == 4) ? GL_RGBA : GL_RGB;
	glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	stbi_image_free(data);
	glBindTexture(GL_TEXTURE_2D, 0);

	return true;
}

bool GameWorld::loadEndingTexture(const char* filepath)
{
	int width, height, channels;
	unsigned char* data = stbi_load(filepath, &width, &height, &channels, 0);

	if (!data) {
		std::cerr << "Failed to load ending image: " << filepath << std::endl;
		return false;
	}

	glGenTextures(1, &endingTextureID_);
	glBindTexture(GL_TEXTURE_2D, endingTextureID_);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	GLenum format = (channels == 4) ? GL_RGBA : GL_RGB;
	glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	stbi_image_free(data);
	glBindTexture(GL_TEXTURE_2D, 0);

	return true;
}

void GameWorld::drawLobby()
{
	// 공유 데이터는 잠금 안에서 복사
	char names[MAX_PLAYER][NAME_LEN]{};
	bool connected[MAX_PLAYER]{};
	bool ready[MAX_PLAYER]{};

	EnterCriticalSection(&g_csNet);

	memcpy(names, g_playerName, sizeof(names));
	memcpy(connected, g_playerConnected, sizeof(connected));
	memcpy(ready, g_playerReady, sizeof(ready));

	LeaveCriticalSection(&g_csNet);

	// 원래 그리기 상태 저장
	GLint oldProgram = 0;
	GLint oldMatrixMode = 0;
	glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
	glGetIntegerv(GL_MATRIX_MODE, &oldMatrixMode);

	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glUseProgram(0);

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

	// 2D 좌표 설정
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, 800, 0, 600);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	// 배경
	glColor3f(0.08f, 0.10f, 0.16f);
	glBegin(GL_QUADS);
	glVertex2f(0, 0);
	glVertex2f(800, 0);
	glVertex2f(800, 600);
	glVertex2f(0, 600);
	glEnd();

	// 문자열 그리기
	auto drawText = [](float x, float y, const char* text) {
		glRasterPos2f(x, y);

		for (const unsigned char* c =
			reinterpret_cast<const unsigned char*>(text);
			*c != '\0'; ++c) {
			glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *c);
		}
		};

	glColor3f(1.0f, 1.0f, 1.0f);
	drawText(80, 520, "MULTIPLAYER LOBBY");

	int playerCount = 0;
	for (int i = 0; i < MAX_PLAYER; ++i) {
		if (connected[i])
			++playerCount;
	}

	char text[128]{};
	sprintf_s(text, sizeof(text),
		"Players: %d / %d", playerCount, MAX_PLAYER);
	drawText(80, 470, text);

	// 각 플레이어의 닉네임과 준비 상태
	for (int i = 0; i < MAX_PLAYER; ++i) {
		float y = 390.0f - i * 70.0f;

		if (!connected[i]) {
			glColor3f(0.55f, 0.55f, 0.55f);

			sprintf_s(text, sizeof(text),
				"Slot %d: Waiting for player...", i + 1);
		}
		else {
			if (ready[i])
				glColor3f(0.3f, 1.0f, 0.5f);
			else
				glColor3f(1.0f, 0.8f, 0.3f);

			sprintf_s(text, sizeof(text),
				"%s%s  -  %s",
				names[i],
				i == g_myId ? " (ME)" : "",
				ready[i] ? "READY" : "NOT READY");
		}

		drawText(80, y, text);
	}

	glColor3f(1.0f, 1.0f, 1.0f);
	drawText(80, 130, "ENTER: Ready / Cancel");
	drawText(80, 90, "Waiting for all 3 players to be ready.");

	// 원래 그리기 상태 복원
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();

	glPopAttrib();
	glUseProgram(static_cast<GLuint>(oldProgram));
	glMatrixMode(static_cast<GLenum>(oldMatrixMode));
}

void GameWorld::drawTitleScreen()
{
	if (titleTextureID_ == 0) {
		std::cout << "No title texture loaded!" << std::endl;
		return;
	}

	// 셰이더 비활성화
	glUseProgram(0);

	// 3D 렌더링 비활성화
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_CULL_FACE);

	// 2D 직교 투영으로 전환
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, glutGet(GLUT_WINDOW_WIDTH), 0, glutGet(GLUT_WINDOW_HEIGHT));

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	// ========================================
	// 여기서 직접 조정 가능
	// ========================================
	float windowWidth = (float)glutGet(GLUT_WINDOW_WIDTH);
	float windowHeight = (float)glutGet(GLUT_WINDOW_HEIGHT);

	// 이미지 크기 및 위치 조정 (원하는 대로 수정하세요!)
	float imageX = 0.0f;           // 이미지 X 시작 위치
	float imageY = 0.0f;           // 이미지 Y 시작 위치
	float imageWidth = windowWidth;   // 이미지 너비
	float imageHeight = windowHeight; // 이미지 높이

	// 텍스처 좌표 조정 (이미지 잘림 방지)
	float texLeft = 0.0f;    // 왼쪽 텍스처 좌표 (0.0 ~ 1.0)
	float texRight = 1.0f;   // 오른쪽 텍스처 좌표 (0.0 ~ 1.0)
	float texTop = 0.0f;     // 위쪽 텍스처 좌표 (0.0 ~ 1.0)
	float texBottom = 1.0f;  // 아래쪽 텍스처 좌표 (0.0 ~ 1.0)
	// ========================================

	// 텍스처 바인딩
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, titleTextureID_);

	// 이미지 그리기
	glColor3f(1.0f, 1.0f, 1.0f);
	glBegin(GL_QUADS);

	// 왼쪽 아래
	glTexCoord2f(texLeft, texBottom);
	glVertex2f(imageX, imageY);

	// 오른쪽 아래
	glTexCoord2f(texRight, texBottom);
	glVertex2f(imageX + imageWidth, imageY);

	// 오른쪽 위
	glTexCoord2f(texRight, texTop);
	glVertex2f(imageX + imageWidth, imageY + imageHeight);

	// 왼쪽 위
	glTexCoord2f(texLeft, texTop);
	glVertex2f(imageX, imageY + imageHeight);
	glEnd();

	glDisable(GL_TEXTURE_2D);

	// 텍스트
	//glColor3f(1.0f, 1.0f, 0.0f);
	//glRasterPos2f(windowWidth / 2.0f - 100.0f, 50.0f);
	//std::string text = "Press Any Key to Start";
	//for (char c : text) {
	//	glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, c);
	//}

	// 원래 상태로 복원
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);

	glEnable(GL_DEPTH_TEST);
}

void GameWorld::drawDisconnectedScreen()
{
	GLint oldProgram = 0;
	GLint oldMatrixMode = 0;

	glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
	glGetIntegerv(GL_MATRIX_MODE, &oldMatrixMode);

	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glUseProgram(0);

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, 800, 0, 600);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	// 배경
	glColor3f(0.08f, 0.10f, 0.16f);
	glBegin(GL_QUADS);
	glVertex2f(0, 0);
	glVertex2f(800, 0);
	glVertex2f(800, 600);
	glVertex2f(0, 600);
	glEnd();

	auto drawText = [](float x, float y, const char* text) {
		glRasterPos2f(x, y);

		for (const unsigned char* c =
			reinterpret_cast<const unsigned char*>(text);
			*c != '\0'; ++c) {
			glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *c);
		}
		};

	glColor3f(1.0f, 0.4f, 0.4f);
	drawText(180, 350, "SERVER DISCONNECTED");

	glColor3f(1.0f, 1.0f, 1.0f);
	drawText(180, 290, "Game stopped.");
	drawText(180, 250, "Press Q to quit.");

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();

	glPopAttrib();
	glUseProgram(static_cast<GLuint>(oldProgram));
	glMatrixMode(static_cast<GLenum>(oldMatrixMode));
}

void GameWorld::drawEndingScreen()
{
	// 닉네임은 공유 데이터이므로 잠금 안에서 복사
	char names[MAX_PLAYER][NAME_LEN]{};

	EnterCriticalSection(&g_csNet);
	memcpy(names, g_playerName, sizeof(names));
	LeaveCriticalSection(&g_csNet);

	// 문자열 끝 보장
	for (int i = 0; i < MAX_PLAYER; ++i)
		names[i][NAME_LEN - 1] = '\0';

	// 기존 OpenGL 상태 저장
	GLint oldProgram = 0;
	GLint oldMatrixMode = 0;

	glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
	glGetIntegerv(GL_MATRIX_MODE, &oldMatrixMode);

	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glUseProgram(0);

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

	// 800 x 600 기준의 2D 화면
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, 800, 0, 600);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	// 배경
	glColor3f(0.08f, 0.10f, 0.16f);
	glBegin(GL_QUADS);
	glVertex2f(0, 0);
	glVertex2f(800, 0);
	glVertex2f(800, 600);
	glVertex2f(0, 600);
	glEnd();

	// 문자열 출력
	auto drawText = [](float x, float y, const char* text) {
		glRasterPos2f(x, y);

		for (const unsigned char* c =
			reinterpret_cast<const unsigned char*>(text);
			*c != '\0'; ++c) {
			glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *c);
		}
		};

	const bool hasResult =
		endingRankCount_ > 0 &&
		endingRankCount_ <= MAX_PLAYER;

	// 제목
	glColor3f(1.0f, 0.85f, 0.25f);

	if (!hasResult) {
		drawText(100, 510, "GAME RESULT");
	}
	else if (g_myId >= 0 &&
		endingRanks_[0].id == g_myId) {
		drawText(100, 510, "YOU WIN!");
	}
	else {
		drawText(100, 510, "GAME OVER");
	}

	if (!hasResult) {
		glColor3f(1.0f, 1.0f, 1.0f);
		drawText(100, 400, "Waiting for server result...");
	}
	else {
		// 표 제목
		glColor3f(1.0f, 1.0f, 1.0f);
		drawText(100, 430, "RANK");
		drawText(250, 430, "PLAYER");
		drawText(600, 430, "STARS");

		// 서버 순서대로 순위 표시
		for (int i = 0; i < endingRankCount_; ++i) {
			const int id = endingRanks_[i].id;
			const int stars = endingRanks_[i].starCount;

			if (id < 0 || id >= MAX_PLAYER)
				continue;

			if (stars < 0 ||
				stars > static_cast<int>(STAR_COUNT))
				continue;

			const float y = 360.0f - i * 70.0f;
			char text[128]{};

			if (id == g_myId)
				glColor3f(0.3f, 1.0f, 0.6f);
			else
				glColor3f(1.0f, 1.0f, 1.0f);

			sprintf_s(text, sizeof(text), "%d", i + 1);
			drawText(100, y, text);

			if (names[id][0] != '\0') {
				sprintf_s(text, sizeof(text), "%s%s",
					names[id],
					id == g_myId ? " (ME)" : "");
			}
			else {
				sprintf_s(text, sizeof(text), "Player %d%s",
					id,
					id == g_myId ? " (ME)" : "");
			}

			drawText(250, y, text);

			sprintf_s(text, sizeof(text), "%d / %u",
				stars, STAR_COUNT);
			drawText(600, y, text);
		}
	}

	glColor3f(0.7f, 0.7f, 0.7f);
	drawText(100, 100, "Q: Quit");

	// 기존 상태 복원
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();

	glPopAttrib();
	glUseProgram(static_cast<GLuint>(oldProgram));
	glMatrixMode(static_cast<GLenum>(oldMatrixMode));
}

void GameWorld::startGame()
{
	gameState_ = GameState::PLAYING;
	gameStarted_ = true;
	std::cout << "Game Started!" << std::endl;
}

void GameWorld::initialize()
{
	std::cout << "Initializing GameWorld..." << std::endl;

	loadTitleTexture("img/title.jpg");
	loadEndingTexture("img/clear.jpg");

	// 플레이어 초기화
	player_.init("obj/uv_sphere.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	player_.setTranslation(spawnPoint_);  // 스폰 포인트에서 시작
	player_.setSelfScale(glm::vec3(0.5f, 0.5f, 0.5f));
	player_.radius_ = 0.5f * player_.getScaleFactor();

	initGhosts();

	// 맵 생성 (순서대로 배치)
	createFloorBlocks();      // 기본 바닥 및 안전지대
	createBounceBlocks();     // 점프 구간
	createBreakableBlocks();  // 함정 다리
	createSpikeBlocks();      // 가시 장애물
	createArrowBlocks();     // 화살표 블럭
	createStars();            // 별 배치
	createItems();

	// 총 별 개수 설정
	totalStars_ = stars_.size();
	collectedStars_ = 0;

	trajectoryPredictor_.init(shaderProgramID_);

	std::cout << "** GameWorld initialized **" << std::endl;
	std::cout << "Total stars: " << totalStars_ << std::endl;
}

void GameWorld::cleanup()
{
	for (auto block : blocks_) delete block;
	for (auto block : bounceBlocks_) delete block;
	for (auto block : breakableBlocks_) delete block;
	for (auto block : spikeBlocks_) delete block;
	for (auto block : arrowBlocks_) delete block;
	for (auto star : stars_) delete star;
	for (auto item : items_) delete item;

	blocks_.clear();
	bounceBlocks_.clear();
	breakableBlocks_.clear();
	spikeBlocks_.clear();
	arrowBlocks_.clear();
	stars_.clear();
	items_.clear();
}

void GameWorld::reset(bool inputX)
{
	cleanup();

	// 플레이어를 마지막 세이브 포인트에서 리셋
	player_.reset();
	if (inputX) {
		spawnPoint_ = glm::vec3(0.0f, 2.0f, 0.0f);  // X 키 입력 시 초기 위치로 리셋
	}
	player_.setTranslation(spawnPoint_);  // 세이브 포인트로 이동
	player_.setSelfScale(glm::vec3(0.5f, 0.5f, 0.5f));
	player_.radius_ = 0.5f * player_.getScaleFactor();
	player_.velocity_ = glm::vec3(0.0f, 0.0f, 0.0f);

	// 아이템 효과 초기화
	for (int i = 0; i < (int)ITEM_TYPE::COUNT; ++i) effectTime_[i] = 0.0f;
	player_.setNoGravity(false);
	player_.setMaxSpeed(5.0f);

	createFloorBlocks();
	createBounceBlocks();
	createBreakableBlocks();
	createSpikeBlocks();
	createArrowBlocks();
	createStars();
	createItems();

	score_ = 0;
	collectedStars_ = 0;  // 별 개수 초기화
	totalStars_ = stars_.size();
	gameStarted_ = true;

	std::cout << "GameWorld reset at spawn point: ("
		<< spawnPoint_.x << ", " << spawnPoint_.y << ", " << spawnPoint_.z << ")" << std::endl;
}

// 세이브 포인트로 리스폰: 낙사할 때와 같은 동작 (별·아이템·별 개수는 유지)
void GameWorld::respawn()
{
	player_.setTranslation(spawnPoint_);
	player_.velocity_ = glm::vec3(0.0f, 0.0f, 0.0f);
	resetBreakableBlocks();     // 부서진 블록 복구
}

void GameWorld::onStarResult(const SC_STAR_RESULT_PACKET& packet)
{
	const int id = packet.id;
	const int count = packet.starCount;

	if (id < 0 || id >= MAX_PLAYER) return;
	if (count < 0 || count > static_cast<int>(STAR_COUNT)) return;

	printf("[StarResult] id=%d, success=%d, count=%d\n", id, static_cast<int>(packet.success), count);

	if (!packet.success) return; // 획득 미인정 시 결과 반영 x
	if (id == g_myId) return; // 자신 별 개수는 충돌 시 이미 반영했기 때문에 제외

	playerStarCount_[id] = count; // 다른 플레이어의 별 개수 서버 값으로 갱신
}

// 아이템 효과 시작: 타이머를 지속 시간으로 맞추고 값 변경
void GameWorld::startEffect(int type) {
	if (type < 0 || type >= (int)ITEM_TYPE::COUNT) return;

	effectTime_[type] = ITEM_DURATION[type];

	if (type == (int)ITEM_TYPE::FLYING) {
		player_.setNoGravity(true);
	}
	else if (type == (int)ITEM_TYPE::ENEMY_SLOW) {
		player_.setMaxSpeed(3.0f);
	}
	// ENEMY_BLIND: 바꿀 값 없음. drawUI가 타이머를 보고 화면을 가림

	printf("[Effect] 시작 type=%d (%.1f초)\n", type, ITEM_DURATION[type]);
}

// 매 프레임 타이머 감소, 0이 되면 원래대로 복구
void GameWorld::updateEffects(float deltaTime)
{
	for (int i = 0; i < (int)ITEM_TYPE::COUNT; ++i) {
		if (effectTime_[i] <= 0.0f) continue;	// 꺼져 있는 효과

		effectTime_[i] -= deltaTime;
		if (effectTime_[i] > 0.0f) continue;	// 아직 남음

		// 방금 끝남 -> 복구
		effectTime_[i] = 0.0f;
		if (i == (int)ITEM_TYPE::FLYING) {
			player_.setNoGravity(false);
		}
		else if (i == (int)ITEM_TYPE::ENEMY_SLOW) {
			player_.setMaxSpeed(5.0f);
		}

		printf("[Effect] 종료 type=%d\n", i);
	}
}

// 서버의 SC_ITEM_RESULT 처리: 다른 사람이 해로운 아이템을 먹었으면 나에게 적용
void GameWorld::onItemResult(const SC_ITEM_RESULT_PACKET& packet)
{
	const int id = packet.id;
	const int type = packet.itemType;

	if (id == g_myId) return;		// 내가 먹은 건 충돌할 때 이미 처리함

	if (type == (int)ITEM_TYPE::ENEMY_BLIND || type == (int)ITEM_TYPE::ENEMY_SLOW) {
		startEffect(type);
	}
}

void GameWorld::update(float deltaTime)
{
	processNetEvents();

	// 연결이 끊겼으면 물리·충돌·효과 업데이트 중단
	if (gameState_ == GameState::DISCONNECTED)
		return;


	// 타이틀: 로그인 응답 확인 (창이 멈추지 않도록 대기 시간 0)
	if (gameState_ == GameState::TITLE && waitingLogin_) {
		if (WaitForSingleObject(g_hLoginEvent, 0) == WAIT_OBJECT_0) {
			waitingLogin_ = false;
			titleMsg_.clear();
			enterLobby();
		}
		else if (GetTickCount() - loginStartTime_ > 3000) {
			waitingLogin_ = false;
			CloseNet();
			titleMsg_ = "Login timeout (server full?)";
		}
	}

	processNetEvents();

	// 서버에서 SC_GAME_START를 받았으면 카운트다운 시작
	int cd;
	EnterCriticalSection(&g_csNet);
	cd = g_startCountdown;
	g_startCountdown = -1;
	LeaveCriticalSection(&g_csNet);

	if (cd >= 0 && (gameState_ == GameState::LOBBY)) {
		startCountdown((float)cd);
	}

	updateGhosts(deltaTime);

	// 카운트다운: 시간이 다 되면 게임 시작
	if (gameState_ == GameState::COUNTDOWN) {
		countdownTime_ -= deltaTime;

		if (countdownTime_ <= 0.0f) {
			startGame();
		}
		return;
	}

	// 타이틀 화면에서는 업데이트 안 함
	if (gameState_ != GameState::PLAYING) {
		return;
	}
	if (!gameStarted_) {
		return;
	}
	updateEffects(deltaTime);
	if (activateGravity_) {
		player_.update(deltaTime);
	}

	// 별 회전 애니메이션
	for (auto star : stars_) {
		glm::vec3 currentRot = star->getRotation();
		star->setRotation(currentRot + glm::vec3(0.0f, 90.0f * deltaTime, 0.0f));
	}

	checkCollisions();

	// 낙사 처리 - 세이브 포인트로 리스폰
	if (player_.getTranslation().y < -15.0f)
	{
		std::cout << "Fell off! Respawning at save point..." << std::endl;
		PlaySound(L"sounds\\dead.wav", NULL, SND_FILENAME | SND_ASYNC);

		// 스폰 포인트로 이동 (맵 초기화 안 함)
		player_.setTranslation(spawnPoint_);
		player_.velocity_ = glm::vec3(0.0f, 0.0f, 0.0f);

		// 부서진 블록 복구
		resetBreakableBlocks();
	}
}

void GameWorld::draw()
{
	if (gameState_ == GameState::DISCONNECTED) {
		drawDisconnectedScreen();
		return;
	}

	// 타이틀 화면이면 타이틀만 그리기
	if (gameState_ == GameState::TITLE) {
		drawTitleScreen();
		drawTitleInput();
		return;
	}

	// 로비 화면 그리기
	if (gameState_ == GameState::LOBBY) {
		drawLobby();
		return;
	}

	if (gameState_ == GameState::ENDING) {
		drawEndingScreen();
		return;
	}

	if (ThirdPersonView_) player_.draw();

	// 궤적 표시가 활성화된 경우에만 그리기
	if (showTrajectory_) {
		// 모든 블록을 하나의 벡터로 수집
		std::vector<ParentModel*> allBlocks;
		for (auto block : blocks_) allBlocks.push_back(block);
		for (auto block : bounceBlocks_) allBlocks.push_back(block);
		// 부서지지 않은 블록만 추가
		for (auto block : breakableBlocks_) {
			if (!block->isBroken_) {
				allBlocks.push_back(block);
			}
		}

		// 플레이어 궤적 예측 표시 (블록 정보 전달)
		trajectoryPredictor_.draw(
			player_.getPosition(),
			player_.velocity_,
			allBlocks,
			50,
			0.05f
		);
	}

	for (auto block : blocks_) block->draw();
	for (auto block : bounceBlocks_) block->draw();

	// 부서지지 않은 블록만 그리기
	for (auto block : breakableBlocks_) {
		if (!block->isBroken_) {
			block->draw();
		}
	}

	for (auto block : spikeBlocks_) block->draw();
	for (auto block : arrowBlocks_) block->draw();
	for (auto star : stars_) star->draw();
	for (auto item : items_) item->draw();

	drawGhosts();	// 고스트 그리기
	drawUI();		// UI 그리기
}

// UI 그리기
void GameWorld::drawUI()
{
	if (gameState_ != GameState::PLAYING && gameState_ != GameState::COUNTDOWN) return;

	// 셰이더 비활성화
	glUseProgram(0);

	// 2D 모드로 전환
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, glutGet(GLUT_WINDOW_WIDTH), 0, glutGet(GLUT_WINDOW_HEIGHT));

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);

	// 별 개수 표시 (왼쪽 위)
	float windowWidth = (float)glutGet(GLUT_WINDOW_WIDTH);
	float windowHeight = (float)glutGet(GLUT_WINDOW_HEIGHT);

	// ENEMY_BLIND 효과: 화면 가운데 원만 보이고 나머지는 검게 가림
	if (effectTime_[(int)ITEM_TYPE::ENEMY_BLIND] > 0.0f) {
		float cx = windowWidth / 2.0f;				// 화면 중심
		float cy = windowHeight / 2.0f;
		float r = windowHeight * 0.25f;				// 보이는 반 원지름
		float R = windowWidth + windowHeight;		// 화면을 다 덮을 만큼 큰 바깥 원
		const int SEG = 64;							// 원을 64조각으로 나눔

		glColor3f(0.0f, 0.0f, 0.0f);
		glBegin(GL_TRIANGLE_STRIP);
		for (int k = 0; k <= SEG; ++k) {						// <= 마지막 점이 처음 점과 이어짐
			float th = 2.0f * 3.141592f * k / SEG;			
			glVertex2f(cx + r * cosf(th), cy + r * sinf(th));		// 안쪽 원 위의 점
			glVertex2f(cx + R * cosf(th), cy + R * sinf(th));		// 바깥 원 위의 점
		}
		glEnd();
	}

	if (gameState_ == GameState::COUNTDOWN) {
		// 카운트다운 숫자 (화면 중앙, 3 → 2 → 1)
		int num = (int)ceilf(countdownTime_);
		if (num < 1) num = 1;
		std::string countText = std::to_string(num);

		glColor3f(1.0f, 1.0f, 0.0f);  // 노란색
		glLineWidth(6.0f);
		glPushMatrix();
		glTranslatef(windowWidth / 2.0f - 40.0f, windowHeight / 2.0f - 60.0f, 0.0f);
		glScalef(1.2f, 1.2f, 1.0f);   // 숫자 크기
		for (char c : countText) {
			glutStrokeCharacter(GLUT_STROKE_ROMAN, c);
		}
		glPopMatrix();
		glLineWidth(1.0f);
	}

	else {
		// 수신 스레드가 수정하는 정보는 잠금 안에서 복사
		char names[MAX_PLAYER][NAME_LEN]{};
		bool connected[MAX_PLAYER]{};
		int myId;

		EnterCriticalSection(&g_csNet);

		memcpy(names, g_playerName, sizeof(names));
		memcpy(connected, g_playerConnected, sizeof(connected));
		myId = g_myId;

		LeaveCriticalSection(&g_csNet);

		// 플레이어마다 한 줄씩 표시
		for (int id = 0; id < MAX_PLAYER; ++id) {
			names[id][NAME_LEN - 1] = '\0';

			char text[128]{};

			if (!connected[id]) {
				glColor3f(0.55f, 0.55f, 0.55f);
				sprintf_s(text, sizeof(text), "Slot %d: --", id + 1);
			}
			else {
				const bool isMe = (id == myId);
				const int stars = isMe ? collectedStars_ : playerStarCount_[id];

				if (isMe)
					glColor3f(1.0f, 1.0f, 0.0f);  // 본인 노란색
				else
					glColor3f(1.0f, 1.0f, 1.0f);  // 상대 흰색

				if (names[id][0] != '\0') {
					sprintf_s(text, sizeof(text),"%s%s: %d / %u",names[id],isMe ? " (ME)" : "",stars,STAR_COUNT);
				}
				else {
					sprintf_s(text, sizeof(text),"Player %d%s: %d / %u",id,isMe ? " (ME)" : "",stars,STAR_COUNT);
				}
			}

			glRasterPos2f(20.0f, windowHeight - 30.0f - id * 28.0f);

			for (const unsigned char* c = reinterpret_cast<const unsigned char*>(text); *c != '\0'; ++c) {
				glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *c);
			}
		}
	}

	// 적용 중인 아이템 효과와 남은 시간 (오른쪽 위)
	if (gameState_ == GameState::PLAYING) {
		const char* effectName[(int)ITEM_TYPE::COUNT] = { "FLYING", "BLIND", "SLOW" };
		const float effectColor[(int)ITEM_TYPE::COUNT][3] = {
			{ 0.3f, 0.8f, 1.0f },     // FLYING: 하늘색 (아이템 상자 색과 같게)
			{ 0.8f, 0.5f, 1.0f },     // BLIND : 연보라 (검은 화면 위에서도 보이게 밝게)
			{ 1.0f, 0.5f, 0.0f },     // SLOW  : 주황
		};

		float y = windowHeight - 30.0f;
		for (int i = 0; i < (int)ITEM_TYPE::COUNT; ++i) {
			if (effectTime_[i] <= 0.0f) continue;       // 꺼진 효과는 안 그림

			char text[32];
			sprintf_s(text, sizeof(text), "%s %.1fs", effectName[i], effectTime_[i]);

			glColor3f(effectColor[i][0], effectColor[i][1], effectColor[i][2]);
			glRasterPos2f(windowWidth - 150.0f, y);
			for (const char* c = text; *c != '\0'; ++c) {
				glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *c);
			}
			y -= 25.0f;                                 // 효과가 여러 개면 한 줄씩 아래로
		}
	}

	// 점수 표시 (왼쪽 위 두 번째 줄)
	glColor3f(0.0f, 1.0f, 1.0f);  // 시안색
	glRasterPos2f(20.0f, windowHeight - 60.0f);

	// std::string scoreText = "Score: " + std::to_string(score_);
	// for (char c : scoreText) {
	// 	glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, c);
	// }

	// 원래 상태로 복원
	glEnable(GL_DEPTH_TEST);

	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

void GameWorld::checkCollisions()
{
	// 일반 블럭
	for (auto block : blocks_) {
		if (player_.checkCollision(block)) {
			player_.onCollision(block);
			PlaySound(L"sounds\\bounce.wav", NULL, SND_FILENAME | SND_ASYNC);
		}
	}

	// 튕기는 블럭
	for (auto block : bounceBlocks_) {
		if (player_.checkCollision(block)) {
			player_.onCollision(block);
			// 바운스 효과음 재생
			PlaySound(L"sounds\\bounce.wav", NULL, SND_FILENAME | SND_ASYNC);
		}
	}

	// 부서지는 블럭
	for (auto block : breakableBlocks_) {
		// 이미 부서진 블록은 건너뛰기
		if (block->isBroken_) continue;

		if (player_.checkCollision(block)) {
			player_.onCollision(block);
			PlaySound(L"sounds\\bounce.wav", NULL, SND_FILENAME | SND_ASYNC);
			block->onCollision(&player_); // 부서짐 체크

			if (block->isBroken_) {
				addScore(10);
				// 블록을 삭제하지 않고 그냥 부서진 상태로 유지
			}
		}
	}

	// 가시 블럭 - 세이브 포인트로 리스폰
	for (auto block : spikeBlocks_) {
		if (player_.checkCollision(block)) {
			std::cout << "Hit spike! Respawning at save point..." << std::endl;
			PlaySound(L"sounds\\dead.wav", NULL, SND_FILENAME | SND_ASYNC);

			// 스폰 포인트로 이동
			player_.setTranslation(spawnPoint_);
			player_.velocity_ = glm::vec3(0.0f, 0.0f, 0.0f);

			// 부서진 블록 복구
			resetBreakableBlocks();
			return;
		}
	}

	// 화살표 블록 충돌 체크
	for (auto block : arrowBlocks_) {
		if (player_.checkCollision(block)) {
			player_.onCollision(block);
		}
	}

	// 별 수집 - 세이브 포인트 업데이트!
	for (auto it = stars_.begin(); it != stars_.end(); ) {
		STAR* star = *it;
		if (player_.checkCollision(star)) {
			player_.onCollision(star);
			star->onCollision(&player_);

			if (star->isCollected_) {

				if (!star->sent_ && g_sock != INVALID_SOCKET) {
					SendStarGet(star->m_id);
					star->sent_ = true;
				}
				
				PlaySound(L"sounds\\star.wav", NULL, SND_FILENAME | SND_ASYNC);
				addScore(50);
				collectedStars_++;  // 별 개수 증가

				if (collectedStars_ >= totalStars_ && g_sock == INVALID_SOCKET) {
					std::cout << "All stars collected! You win!" << std::endl;
					gameState_ = GameState::ENDING;

					PlaySound(L"sounds\\clear.wav", NULL, SND_FILENAME | SND_ASYNC);
				}

				// 세이브 포인트 업데이트 (별 위치로)
				spawnPoint_ = star->getPosition();
				spawnPoint_.y += 2.0f;  // 약간 위로 (별보다 위에서 스폰)

				std::cout << "Star collected! (" << collectedStars_ << "/" << totalStars_ << ")" << std::endl;
				std::cout << "Save point updated: (" << spawnPoint_.x << ", " << spawnPoint_.y << ", " << spawnPoint_.z << ")" << std::endl;

				delete star;
				it = stars_.erase(it);
				continue;
			}
		}
		++it;
	}

	// 아이템 획득
	for (auto it = items_.begin(); it != items_.end(); ) {
		ITEM* item = *it;
		if (player_.checkCollision(item)) {
			player_.onCollision(item);
			item->onCollision(&player_);

			if (item->isCollected_) {

				if (!item->sent_ && g_sock != INVALID_SOCKET) {
					SendItemGet(item->m_id);
					item->sent_ = true;
				}

				if (item->m_type == (int)ITEM_TYPE::FLYING) {
					startEffect(item->m_type);			// 이로운 아이템만 나에게 적용
				}
				

				delete item;
				it = items_.erase(it);
				continue;
			}
		}
		++it;
	}
}

void GameWorld::addBlock(BLOCK* block) { blocks_.push_back(block); }
void GameWorld::addBounceBlock(BOUNCE_BLOCK* block) { bounceBlocks_.push_back(block); }
void GameWorld::addBreakableBlock(BREAKABLE_BLOCK* block) { breakableBlocks_.push_back(block); }
void GameWorld::addSpikeBlock(SPIKE_BLOCK* block) { spikeBlocks_.push_back(block); }
void GameWorld::addArrowBlock(ARROW_BLOCK* block) { arrowBlocks_.push_back(block); }
void GameWorld::addStar(STAR* star) { stars_.push_back(star); }

// ==========================================
//              레벨 디자인 구현
// ==========================================

void GameWorld::createFloorBlocks()
{
	// ==========================================
	//          SECTION 1: 시작 구역
	// ==========================================
	// 1-1. 시작 플랫폼 (3x3 안전지대) - 바운스로 변경
	for (int x = -1; x <= 1; x++) {
		for (int z = -1; z <= 1; z++) {
			BOUNCE_BLOCK* block = new BOUNCE_BLOCK();
			block->init("obj/uv_cube.obj", shaderProgramID_, 0.3f, 0.3f, 0.3f);
			block->loadTexture("img/default.png");
			block->setTranslation(glm::vec3(x * 2.0f, -1.0f, z * 2.0f));
			block->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
			blocks_.push_back(block);
		}
	}

	// ==========================================
	//     SECTION 2: 좁은 징검다리 (난이도 상)
	// ==========================================
	// 2-1. 일직선 징검다리 (작은 발판들) - 바운스로 변경
	for (int i = 1; i <= 5; i++) {
		BOUNCE_BLOCK* block = new BOUNCE_BLOCK();
		block->init("obj/uv_cube.obj", shaderProgramID_, 0.5f, 0.5f, 0.5f);
		block->loadTexture("img/default.png");
		block->setTranslation(glm::vec3(0.0f, -1.0f - i * 0.3f, -2.0f - (i * 2.5f)));
		block->setSelfScale(glm::vec3(0.6f, 0.6f, 0.6f));
		blocks_.push_back(block);
	}

	// 2-2. 지그재그 구간 - 바운스로 변경
	for (int i = 0; i < 4; i++) {
		BOUNCE_BLOCK* block = new BOUNCE_BLOCK();
		block->init("obj/uv_cube.obj", shaderProgramID_, 0.5f, 0.5f, 0.5f);
		block->loadTexture("img/default.png");
		float xOffset = (i % 2 == 0) ? -2.0f : 2.0f;
		block->setTranslation(glm::vec3(xOffset, -2.5f, -17.0f - (i * 3.0f)));
		block->setSelfScale(glm::vec3(0.7f, 0.7f, 0.7f));
		blocks_.push_back(block);
	}

	// ==========================================
	//     SECTION 3: 첫 번째 화살표 + 착지 구역
	// ==========================================
	// 3-1. 화살표 발사대 발판 - 바운스로 변경
	BOUNCE_BLOCK* arrowPlatform1 = new BOUNCE_BLOCK();
	arrowPlatform1->init("obj/uv_cube.obj", shaderProgramID_, 0.4f, 0.4f, 0.4f);
	arrowPlatform1->loadTexture("img/default.png");
	arrowPlatform1->setTranslation(glm::vec3(2.0f, -2.5f, -30.0f));
	arrowPlatform1->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	blocks_.push_back(arrowPlatform1);

	// 3-2. 화살표 착지 플랫폼 (높은 곳) - 바운스로 변경
	for (int x = -1; x <= 1; x++) {
		BOUNCE_BLOCK* block = new BOUNCE_BLOCK();
		block->init("obj/uv_cube.obj", shaderProgramID_, 0.6f, 0.6f, 0.6f);
		block->loadTexture("img/default.png");
		block->setTranslation(glm::vec3(x * 2.0f, 5.0f, -45.0f));
		block->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
		blocks_.push_back(block);
	}

	// ==========================================
	//     SECTION 4: 부서지는 다리 + 바운스 조합
	// ==========================================
	// 4-1. 좁은 안전 발판 - 바운스로 변경
	BOUNCE_BLOCK* safe1 = new BOUNCE_BLOCK();
	safe1->init("obj/uv_cube.obj", shaderProgramID_, 0.5f, 0.5f, 0.5f);
	safe1->loadTexture("img/default.png");
	safe1->setTranslation(glm::vec3(0.0f, 5.0f, -50.0f));
	safe1->setSelfScale(glm::vec3(0.8f, 0.8f, 0.8f));
	blocks_.push_back(safe1);

	// 4-2. 낮은 바운스 착지 구역 - 바운스로 변경
	for (int x = -1; x <= 1; x++) {
		BOUNCE_BLOCK* block = new BOUNCE_BLOCK();
		block->init("obj/uv_cube.obj", shaderProgramID_, 0.5f, 0.5f, 0.5f);
		block->loadTexture("img/default.png");
		block->setTranslation(glm::vec3(x * 2.0f, -1.0f, -60.0f));
		block->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
		blocks_.push_back(block);
	}

	// ==========================================
	//     SECTION 5: 연속 화살표 스테이지
	// ==========================================
	// 5-1. 두 번째 화살표 발사대 - 바운스로 변경
	BOUNCE_BLOCK* arrowPlatform2 = new BOUNCE_BLOCK();
	arrowPlatform2->init("obj/uv_cube.obj", shaderProgramID_, 0.4f, 0.4f, 0.4f);
	arrowPlatform2->loadTexture("img/default.png");
	arrowPlatform2->setTranslation(glm::vec3(-3.0f, -1.0f, -65.0f));
	arrowPlatform2->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	blocks_.push_back(arrowPlatform2);

	// 5-2. 중간 전환 플랫폼 - 바운스로 변경
	BOUNCE_BLOCK* midPlatform = new BOUNCE_BLOCK();
	midPlatform->init("obj/uv_cube.obj", shaderProgramID_, 0.5f, 0.5f, 0.5f);
	midPlatform->loadTexture("img/default.png");
	midPlatform->setTranslation(glm::vec3(-3.0f, 2.0f, -80.0f));
	midPlatform->setSelfScale(glm::vec3(1.2f, 1.2f, 1.2f));
	blocks_.push_back(midPlatform);

	// 5-3. 세 번째 화살표 발사대 - 바운스로 변경
	BOUNCE_BLOCK* arrowPlatform3 = new BOUNCE_BLOCK();
	arrowPlatform3->init("obj/uv_cube.obj", shaderProgramID_, 0.4f, 0.4f, 0.4f);
	arrowPlatform3->loadTexture("img/default.png");
	arrowPlatform3->setTranslation(glm::vec3(0.0f, 2.0f, -85.0f));
	arrowPlatform3->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	blocks_.push_back(arrowPlatform3);

	// ==========================================
	//     SECTION 6: 가시 미로 구간
	// ==========================================
	// 6-1. 가시 앞 발판 - 바운스로 변경
	BOUNCE_BLOCK* spikeEntry = new BOUNCE_BLOCK();
	spikeEntry->init("obj/uv_cube.obj", shaderProgramID_, 0.5f, 0.5f, 0.5f);
	spikeEntry->loadTexture("img/default.png");
	spikeEntry->setTranslation(glm::vec3(0.0f, 7.0f, -100.0f));
	spikeEntry->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	blocks_.push_back(spikeEntry);

	// 6-2. 가시 후 안전 발판 - 바운스로 변경
	BOUNCE_BLOCK* spikeExit = new BOUNCE_BLOCK();
	spikeExit->init("obj/uv_cube.obj", shaderProgramID_, 0.5f, 0.5f, 0.5f);
	spikeExit->loadTexture("img/default.png");
	spikeExit->setTranslation(glm::vec3(0.0f, 7.0f, -115.0f));
	spikeExit->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	blocks_.push_back(spikeExit);

	// ==========================================
	//     SECTION 7: 최종 점프 챌린지
	// ==========================================
	// 7-1. 높이가 다른 계단식 발판 - 바운스로 변경
	for (int i = 0; i < 5; i++) {
		BOUNCE_BLOCK* block = new BOUNCE_BLOCK();
		block->init("obj/uv_cube.obj", shaderProgramID_, 0.6f, 0.6f, 0.6f);
		block->loadTexture("img/default.png");
		block->setTranslation(glm::vec3(0.0f, 7.0f + i * 1.5f, -120.0f - (i * 4.0f)));
		block->setSelfScale(glm::vec3(0.8f, 0.8f, 0.8f));
		blocks_.push_back(block);
	}

	// ==========================================
	//     SECTION 8: 도착 지점 (Goal)
	// ==========================================
	for (int x = -2; x <= 2; x++) {
		for (int z = 0; z < 3; z++) {
			BOUNCE_BLOCK* block = new BOUNCE_BLOCK();
			block->init("obj/uv_cube.obj", shaderProgramID_, 1.0f, 0.84f, 0.0f); // 금색
			block->loadTexture("img/default.png");
			block->setTranslation(glm::vec3(x * 2.0f, 14.0f, -142.0f - (z * 2.0f)));
			block->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
			blocks_.push_back(block);
		}
	}
}

void GameWorld::createBounceBlocks()
{
	// 바운스 1: 첫 번째 높이 극복용
	BOUNCE_BLOCK* bounce1 = new BOUNCE_BLOCK();
	bounce1->init("obj/uv_cube.obj", shaderProgramID_, 0.0f, 0.5f, 1.0f);
	bounce1->loadTexture("img/default.png");
	bounce1->setTranslation(glm::vec3(0.0f, -4.0f, -18.0f));
	bounce1->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	bounceBlocks_.push_back(bounce1);

	// 바운스 2: 고공 점프용 (부서지는 다리 전)
	BOUNCE_BLOCK* bounce2 = new BOUNCE_BLOCK();
	bounce2->init("obj/uv_cube.obj", shaderProgramID_, 0.0f, 0.5f, 1.0f);
	bounce2->loadTexture("img/default.png");
	bounce2->setTranslation(glm::vec3(0.0f, 3.5f, -52.0f));
	bounce2->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	bounceBlocks_.push_back(bounce2);

	// 바운스 3: 최종 구간 진입용
	BOUNCE_BLOCK* bounce3 = new BOUNCE_BLOCK();
	bounce3->init("obj/uv_cube.obj", shaderProgramID_, 0.0f, 0.5f, 1.0f);
	bounce3->loadTexture("img/default.png");
	bounce3->setTranslation(glm::vec3(0.0f, 5.0f, -117.0f));
	bounce3->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	bounceBlocks_.push_back(bounce3);
}

void GameWorld::createBreakableBlocks()
{
	// 부서지는 다리 1: 바운스 후 빠르게 통과해야 함
	for (int i = 0; i < 4; i++) {
		BREAKABLE_BLOCK* block = new BREAKABLE_BLOCK();
		block->init("obj/uv_cube.obj", shaderProgramID_, 1.0f, 0.0f, 1.0f);
		block->loadTexture("img/breakable.png");
		block->setTranslation(glm::vec3(0.0f, 5.0f, -54.0f - (i * 1.8f)));
		block->setSelfScale(glm::vec3(0.7f, 0.7f, 0.7f));
		breakableBlocks_.push_back(block);
	}

	// 부서지는 다리 2: 연속 점프 필요
	for (int i = 0; i < 3; i++) {
		BREAKABLE_BLOCK* block = new BREAKABLE_BLOCK();
		block->init("obj/uv_cube.obj", shaderProgramID_, 1.0f, 0.0f, 1.0f);
		block->loadTexture("img/breakable.png");
		float xOffset = (i % 2 == 0) ? -1.5f : 1.5f;
		block->setTranslation(glm::vec3(xOffset, 7.0f, -105.0f - (i * 3.0f)));
		block->setSelfScale(glm::vec3(0.8f, 0.8f, 0.8f));
		breakableBlocks_.push_back(block);
	}
}

void GameWorld::createSpikeBlocks()
{
	// 가시 1: 낮은 가시 (점프로 통과)
	SPIKE_BLOCK* spike1 = new SPIKE_BLOCK();
	spike1->init("obj/uv_cube.obj", shaderProgramID_, 1.0f, 0.0f, 0.0f);
	spike1->loadTexture("img/spike.png");
	spike1->setTranslation(glm::vec3(0.0f, -2.5f, -28.0f));
	spike1->setSelfScale(glm::vec3(1.0f, 0.4f, 1.5f));
	spikeBlocks_.push_back(spike1);

	// 가시 2: 지그재그 구간 중간
	SPIKE_BLOCK* spike2 = new SPIKE_BLOCK();
	spike2->init("obj/uv_cube.obj", shaderProgramID_, 1.0f, 0.0f, 0.0f);
	spike2->loadTexture("img/spike.png");
	spike2->setTranslation(glm::vec3(0.0f, -2.5f, -23.0f));
	spike2->setSelfScale(glm::vec3(0.8f, 0.4f, 0.8f));
	spikeBlocks_.push_back(spike2);

	// 가시 3: 가시 미로 구간 (3개 배치)
	for (int i = 0; i < 3; i++) {
		SPIKE_BLOCK* spike = new SPIKE_BLOCK();
		spike->init("obj/uv_cube.obj", shaderProgramID_, 1.0f, 0.0f, 0.0f);
		spike->loadTexture("img/spike.png");
		spike->setTranslation(glm::vec3(0.0f, 6.5f, -107.0f - (i * 2.5f)));
		spike->setSelfScale(glm::vec3(0.6f, 0.5f, 1.2f));
		spikeBlocks_.push_back(spike);
	}
}

void GameWorld::createArrowBlocks()
{
	// 화살표 1: 수평 + 상승 (첫 번째 화살표 구간)
	ARROW_BLOCK* arrow1 = new ARROW_BLOCK();
	arrow1->init("obj/uv_cube.obj", shaderProgramID_, 0.0f, 1.0f, 0.0f);
	arrow1->loadTexture("img/arrow.png");
	arrow1->setTranslation(glm::vec3(2.0f, -1.5f, -32.0f));
	arrow1->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	arrow1->setArrowDirection(glm::vec3(0.0f, 0.5f, -1.0f));
	arrow1->launchSpeed_ = 15.0f;
	arrowBlocks_.push_back(arrow1);

	// 화살표 2: 옆으로 + 하강 (두 번째 화살표 구간)
	ARROW_BLOCK* arrow2 = new ARROW_BLOCK();
	arrow2->init("obj/uv_cube.obj", shaderProgramID_, 0.0f, 1.0f, 0.0f);
	arrow2->loadTexture("img/arrow.png");
	arrow2->setTranslation(glm::vec3(-3.0f, 0.5f, -67.0f));
	arrow2->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	arrow2->setArrowDirection(glm::vec3(0.0f, 0.3f, -1.0f));
	arrow2->launchSpeed_ = 18.0f;
	arrowBlocks_.push_back(arrow2);

	// 화살표 3: 급상승 (세 번째 화살표 구간)
	ARROW_BLOCK* arrow3 = new ARROW_BLOCK();
	arrow3->init("obj/uv_cube.obj", shaderProgramID_, 0.0f, 1.0f, 0.0f);
	arrow3->loadTexture("img/arrow.png");
	arrow3->setTranslation(glm::vec3(0.0f, 3.0f, -87.0f));
	arrow3->setSelfScale(glm::vec3(1.0f, 1.0f, 1.0f));
	arrow3->setArrowDirection(glm::vec3(0.0f, 0.8f, -0.5f));
	arrow3->launchSpeed_ = 20.0f;
	arrowBlocks_.push_back(arrow3);
}

void GameWorld::createStars()
{
	for (int i = 0; i < STAR_COUNT; ++i) {
		STAR* s = new STAR();
		s->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
		s->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
		s->setTranslation(glm::vec3(STAR_POS[i][0], STAR_POS[i][1], STAR_POS[i][2]));
		s->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
		s->m_id = i;
		stars_.push_back(s);
	}
	//// 별 1: 시작 지점 (튜토리얼)
	//STAR* star1 = new STAR();
	//star1->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star1->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star1->setTranslation(glm::vec3(0.0f, 2.0f, 0.0f));
	//star1->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
	//stars_.push_back(star1);

	//// 별 2: 징검다리 중간 (어려움)
	//STAR* star2 = new STAR();
	//star2->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star2->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star2->setTranslation(glm::vec3(0.0f, 0.5f, -10.0f));
	//star2->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
	//stars_.push_back(star2);

	//// 별 3: 첫 화살표 착지 지점
	//STAR* star3 = new STAR();
	//star3->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star3->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star3->setTranslation(glm::vec3(0.0f, 8.0f, -45.0f));
	//star3->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
	//stars_.push_back(star3);

	//// 별 4: 부서지는 다리 끝
	//STAR* star4 = new STAR();
	//star4->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star4->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star4->setTranslation(glm::vec3(0.0f, 2.0f, -60.0f));
	//star4->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
	//stars_.push_back(star4);

	//// 별 5: 중간 전환 플랫폼
	//STAR* star5 = new STAR();
	//star5->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star5->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star5->setTranslation(glm::vec3(-3.0f, 5.0f, -80.0f));
	//star5->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
	//stars_.push_back(star5);

	//// 별 6: 가시 미로 위 (매우 어려움)
	//STAR* star6 = new STAR();
	//star6->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star6->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star6->setTranslation(glm::vec3(0.0f, 10.0f, -107.0f));
	//star6->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
	//stars_.push_back(star6);

	//// 별 7: 최종 계단 중간
	//STAR* star7 = new STAR();
	//star7->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star7->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star7->setTranslation(glm::vec3(0.0f, 12.0f, -130.0f));
	//star7->setSelfScale(glm::vec3(0.15f, 0.3f, 0.15f));
	//stars_.push_back(star7);

	//// 별 8: 골인 지점 (보너스)
	//STAR* star8 = new STAR();
	//star8->init("obj/star.obj", shaderProgramID_, 1.0f, 1.0f, 0.0f);
	//star8->setRotation(glm::vec3(90.0f, 0.0f, 0.0f));
	//star8->setTranslation(glm::vec3(0.0f, 17.0f, -143.0f));
	//star8->setSelfScale(glm::vec3(0.2f, 0.4f, 0.2f)); // 큰 별
	//stars_.push_back(star8);
}

void GameWorld::createItems()
{
	const std::array<glm::vec3, (int)ITEM_TYPE::COUNT> colors = {
		glm::vec3(0.3f, 0.8f, 1.0f),		// FLYING		: 하늘색 (나에게 이로움)
		glm::vec3(0.6f, 0.2f, 0.8f),		// ENEMY_BLIND	: 보라 (상대 시야 방해)
		glm::vec3(1.0f, 0.5f, 0.0f)			// ENEMY_SLOW	: 주황 (상대 감속)
	};

	for (int i = 0; i < ITEM_COUNT; ++i) {
		const ItemData& data = ITEM_LIST[i];
		const glm::vec3& c = colors[(int)data.type];

		ITEM* item = new ITEM();
		item->init("obj/uv_cube.obj", shaderProgramID_, c.r, c.g, c.b);
		item->setTranslation(glm::vec3(data.x, data.y, data.z));
		item->setSelfScale(glm::vec3(0.4f, 0.4f, 0.4f));
		item->m_id = i;
		item->m_type = (int)data.type;
		items_.push_back(item);
	}
}

void GameWorld::initGhosts()
{
	// id별 고스트 색 (나 == 노랑)
	const std::array<glm::vec3, MAX_PLAYER> colors = {
		glm::vec3(1.0f, 0.3f, 0.3f),	// 빨강
		glm::vec3(0.3f, 0.5f, 1.0f),	// 파랑
		glm::vec3(0.3f, 1.0f, 0.4f)		// 초록
	};

	for (size_t i = 0; i < ghosts_.size(); ++i) {
		ghosts_[i].init("obj/uv_sphere.obj", shaderProgramID_, colors[i].r, colors[i].g, colors[i].b);
		ghosts_[i].setSelfScale(glm::vec3(0.5f, 0.5f, 0.5f));
		ghostActive_[i] = false;
	}
}

void GameWorld::drawGhosts()
{
	GLint alphaLoc = glGetUniformLocation(shaderProgramID_, "alpha");

	// 반투명 설정
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	glUniform1f(alphaLoc, 0.4f);

	// 보이는 고스트만 그리기
	for (size_t i = 0; i < ghosts_.size(); ++i) {
		if (!ghostActive_[i]) continue;
		if ((int)i == g_myId) continue;
		ghosts_[i].setTranslation(ghostPos_[i]);
		ghosts_[i].draw();
	}

	// 원래대로 되돌리기
	glUniform1f(alphaLoc, 1.0f);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

void GameWorld::updateGhosts(float deltaTime)
{
	// 수신 스레드가 쓴 위치를 락 안에서 복사만
	GhostNetData net[MAX_PLAYER];
	EnterCriticalSection(&g_csNet);
	memcpy(net, g_ghostNet, sizeof(net));
	for (int i = 0; i < MAX_PLAYER; ++i) g_ghostNet[i].updated = false;
	LeaveCriticalSection(&g_csNet);

	// 락 밖에서 보간 적용
	const float LERP_SPEED = 15.0f;   // 클수록 빨리 따라감 (15면 약 0.1초 안에 거의 도착)
	const float SNAP_DIST = 5.0f;     // 이보다 멀면 순간이동 (리스폰 등)
	float t = LERP_SPEED * deltaTime;
	if (t > 1.0f) t = 1.0f;           // 한 프레임에 목표를 넘어가지 않게

	for (int i = 0; i < MAX_PLAYER; ++i) {
		if (!net[i].active) {
			ghostActive_[i] = false;
			continue;
		}

		ghostTarget_[i] = glm::vec3(net[i].x, net[i].y, net[i].z);       // 서버가 준 위치

		// 처음 나타났거나 너무 멀리 떨어졌으면 -> 바로 그 자리로
		if (!ghostActive_[i] || glm::length(ghostTarget_[i] - ghostPos_[i]) > SNAP_DIST) {
			ghostPos_[i] = ghostTarget_[i];
		}
		else {
			// 남은 거리의 t만큼 다가가기
			ghostPos_[i] += (ghostTarget_[i] - ghostPos_[i]) * t;
		}

		ghostActive_[i] = true;
	}
}

void GameWorld::resetBreakableBlocks()
{
	for (auto block : breakableBlocks_) {
		block->isBroken_ = false;
	}
	std::cout << "Breakable blocks restored!" << std::endl;
}

void GameWorld::processNetEvents()
{
	std::queue<NetEvent> events;
	PopNetEvents(events);                        // 락은 이 안에서만 잡힘

	while (!events.empty()) {
		NetEvent& ev = events.front();

		switch (ev.type) {
		case SC_STAR_RESULT:
			onStarResult(*(SC_STAR_RESULT_PACKET*)ev.data);
			break;
		case SC_ITEM_RESULT:
			onItemResult(*(SC_ITEM_RESULT_PACKET*)ev.data);
			break;
		case SC_GAME_END:
			onGameEnd(*(SC_GAME_END_PACKET*)ev.data);
			break;
		case SC_LEAVE:
			// 이탈 고스트 제거
			std::cout << "[EVENT] leave" << std::endl;
			break;
		case NET_SERVER_DISCONNECTED:
		{
			// 정상 경기 종료로 순위표가 열린 경우에는 유지
			// 의도적으로 연결을 닫은 오프라인 상태도 제외
			if (g_sock != INVALID_SOCKET &&
				gameState_ != GameState::ENDING) {
				gameStarted_ = false;
				gameState_ = GameState::DISCONNECTED;

				printf("[Game] 서버 연결 끊김: 게임 진행 중단\n");
			}
			break;
		}
		}
		events.pop();
	}
}

// 타이틀 키 입력
void GameWorld::onTitleKey(unsigned char key)
{
	if (waitingLogin_) return;                       // 로그인 대기 중엔 입력 무시

	std::string& field = (inputField_ == 0) ? inputIp_ : inputName_;

	if (key == '\t') { inputField_ = 1 - inputField_; return; }
	if (key == '\b') { if (!field.empty()) field.pop_back(); return; }
	if (key == '\r') { tryConnect(); return; }

	if (inputField_ == 0) {                          // IP: 숫자와 점만
		if ((isdigit(key) || key == '.') && field.size() < 15) field += key;
	}
	else {                                           // 닉네임: 영문, 숫자, _
		if ((isalnum(key) || key == '_') && field.size() < NAME_LEN - 1) field += key;
	}
}

static void DrawStroke(float x, float y, float s, const std::string& text)
{
	glPushMatrix();
	glTranslatef(x, y, 0.0f);
	glScalef(s, s, 1.0f);
	for (char c : text) glutStrokeCharacter(GLUT_STROKE_MONO_ROMAN, c);
	glPopMatrix();
}

void GameWorld::onGameEnd(const SC_GAME_END_PACKET& packet)
{
	if (packet.type != SC_GAME_END ||
		packet.size != sizeof(SC_GAME_END_PACKET))
		return;

	const int count = packet.count;

	// 순위에 포함된 인원 검사
	if (count <= 0 || count > MAX_PLAYER)
		return;

	// 순위 데이터 전체를 먼저 검사
	bool valid = true;
	bool seen[MAX_PLAYER]{};

	for (int i = 0; i < count; ++i) {
		const int id = packet.rank[i].id;
		const int stars = packet.rank[i].starCount;

		if (id < 0 || id >= MAX_PLAYER ||
			stars < 0 || stars > static_cast<int>(STAR_COUNT)) {
			valid = false;
			break;                       // 루프 탈출 (그대로)
		}

		// 같은 플레이어가 두 번 들어간 결과는 무시
		if (seen[id]) {
			valid = false;
			break;                       // 루프 탈출 (그대로)
		}

		seen[id] = true;
	}

	if (!valid) {
		printf("[GameEnd] invalid rank data\n");
		return;
	}

	// 서버가 정렬한 순서를 그대로 저장
	for (int i = 0; i < MAX_PLAYER; ++i)
		endingRanks_[i] = {};

	for (int i = 0; i < count; ++i)
		endingRanks_[i] = packet.rank[i];

	endingRankCount_ = count;

	// 결과 저장 후 종료 화면으로 전환
	gameStarted_ = false;
	gameState_ = GameState::ENDING;

	printf("[GameEnd] rank received: %d players\n", count);
	for (int i = 0; i < count; ++i) {
		printf("  %d: id=%d, stars=%d\n",
			i + 1,
			static_cast<int>(endingRanks_[i].id),
			static_cast<int>(endingRanks_[i].starCount));
	}
}

void GameWorld::drawTitleInput()
{
	float w = (float)glutGet(GLUT_WINDOW_WIDTH);
	float h = (float)glutGet(GLUT_WINDOW_HEIGHT);
	float s = h * 0.00022f;                  // 글자 배율 (창 높이 비례)
	float lineH = 150.0f * s;
	float bw = w * 0.45f, bh = lineH * 4.6f;
	float bx = (w - bw) * 0.5f, by = h * 0.12f;

	glUseProgram(0);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_TEXTURE_2D);

	glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
	gluOrtho2D(0, w, 0, h);
	glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();

	// 반투명 판
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
	glBegin(GL_QUADS);
	glVertex2f(bx, by); glVertex2f(bx + bw, by);
	glVertex2f(bx + bw, by + bh); glVertex2f(bx, by + bh);
	glEnd();
	glDisable(GL_BLEND);

	bool blink = (GetTickCount() / 500) % 2 == 0;    // 0.5초마다 커서 깜빡임
	float tx = bx + lineH * 0.5f;
	float ty = by + bh - lineH * 1.2f;

	glLineWidth(3.0f);
	if (inputField_ == 0) glColor3f(1, 1, 0); else glColor3f(1, 1, 1);
	DrawStroke(tx, ty, s, "IP   : " + inputIp_ + (inputField_ == 0 && blink ? "_" : ""));

	if (inputField_ == 1) glColor3f(1, 1, 0); else glColor3f(1, 1, 1);
	DrawStroke(tx, ty - lineH, s, "NAME : " + inputName_ + (inputField_ == 1 && blink ? "_" : ""));

	glColor3f(0.7f, 0.7f, 0.7f);
	DrawStroke(tx, ty - lineH * 2, s * 0.6f, "[Tab] switch  [Enter] connect  (IP 0 = offline)");

	if (!titleMsg_.empty()) {
		glColor3f(1.0f, 0.4f, 0.4f);
		DrawStroke(tx, ty - lineH * 3, s * 0.7f, titleMsg_);
	}
	glLineWidth(1.0f);

	glMatrixMode(GL_PROJECTION); glPopMatrix();
	glMatrixMode(GL_MODELVIEW);  glPopMatrix();
	glEnable(GL_DEPTH_TEST);
}

// Enter: 접속 시도
void GameWorld::tryConnect()
{
	if (inputIp_ == "0") {                           // 오프라인
		titleMsg_.clear();
		enterLobby();
		return;
	}
	if (inputName_.empty()) {
		titleMsg_ = "Enter a nickname";
		inputField_ = 1;
		return;
	}
	if (!ConnectServer(inputIp_.c_str())) {
		titleMsg_ = "Connection failed. Check IP / server.";
		return;
	}
	SendLogin(inputName_.c_str());
	waitingLogin_ = true;
	loginStartTime_ = GetTickCount();
	titleMsg_ = "Logging in...";
}
