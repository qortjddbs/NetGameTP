#pragma once

// ===== 별 =====
const unsigned int STAR_COUNT = 7;
const float STAR_RADIUS_CHECK = 3.0f;
const float STAR_POS[STAR_COUNT][3] = {
    { 0.0f,  0.5f,  -10.0f}, { 0.0f,  8.0f,  -45.0f}, { 0.0f,  2.0f,  -60.0f},
    {-3.0f,  5.0f,  -80.0f}, { 0.0f, 10.0f, -107.0f}, { 0.0f, 12.0f, -130.0f},
    { 0.0f, 17.0f, -143.0f}
};

// ===== 아이템 =====
enum class ITEM_TYPE : unsigned char {
    FLYING,
    ENEMY_BLIND,
    ENEMY_SLOW,
    COUNT
};

const float ITEM_DURATION[(int)ITEM_TYPE::COUNT] = { 5.0f, 10.0f, 5.0f };   // 효과 지속 시간(초)

struct ItemData { 
    ITEM_TYPE type;
    float x, y, z;
};

const unsigned int ITEM_COUNT = 9;
const float ITEM_RADIUS_CHECK = 3.0f;
const ItemData ITEM_LIST[ITEM_COUNT] = {
    // 위치 = 지나가는 발판 윗면 + 1.5 (바운스 중 반드시 지나가는 높이)
    { ITEM_TYPE::FLYING,       0.0f,  0.2f,   -7.0f },   // 징검다리
    { ITEM_TYPE::ENEMY_SLOW,   2.0f, -0.6f,  -20.0f },   // 지그재그
    { ITEM_TYPE::ENEMY_BLIND,  2.0f, -0.5f,  -30.0f },   // 화살표1 발사대
    { ITEM_TYPE::FLYING,       0.0f,  6.9f,  -50.0f },   // 부서지는 다리 앞
    { ITEM_TYPE::ENEMY_SLOW,   2.0f,  1.0f,  -60.0f },   // 낮은 착지 구역
    { ITEM_TYPE::ENEMY_BLIND,  0.0f,  4.0f,  -85.0f },   // 화살표3 발사대
    { ITEM_TYPE::FLYING,       0.0f,  9.0f, -100.0f },   // 가시 미로 앞
    { ITEM_TYPE::ENEMY_SLOW,   0.0f,  9.0f, -115.0f },   // 가시 미로 뒤
    { ITEM_TYPE::ENEMY_BLIND,  0.0f, 10.4f, -124.0f },   // 계단 2번째 칸
};
