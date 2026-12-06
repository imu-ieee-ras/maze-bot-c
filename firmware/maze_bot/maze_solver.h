#pragma once

#include <stdint.h>

namespace maze {

constexpr uint8_t MAX_NODES = 24;
constexpr uint8_t NONE = 255;
constexpr uint8_t STATES = MAX_NODES * 4;

enum Heading : uint8_t { N, E, S, W };
enum Edge : uint8_t { UNKNOWN, WALL, OPEN };
enum Status : uint8_t { RUNNING, FOUND, EXHAUSTED, FAULT };

struct Pose {
    int16_t x;
    int16_t y;
    Heading heading;
};

struct Observation {
    Edge left;
    Edge front;
    Edge right;
    bool exit;
};

struct Arrival {
    Pose pose;
    uint16_t distanceCm;
};
//Bir karar noktasina gozlem yapip düz koridor boyunca ilerleyerek sonraki dec pointe ulaşın ve sonucu reportlamadan önce durur

class Hardware {
public:
    virtual bool observe(Observation& observation) = 0;
    virtual bool traverse(Heading direction, Arrival& arrival) = 0;
    virtual void stop() = 0;
    virtual ~Hardware() = default;
};

struct Node {
    int16_t x;
    int16_t y;
    uint16_t length[4];
    uint8_t next[4];
    uint8_t known;
    uint8_t open;
    bool visited;
};

class Graph {
public:
    Node nodes[MAX_NODES];
    uint8_t count = 0;

    uint8_t add(int16_t x, int16_t y);
    uint8_t locate(int16_t x, int16_t y) const;
    bool mark(uint8_t nodeId, Heading direction, Edge edge);
    bool link(uint8_t from, Heading direction, uint8_t to, uint16_t length);
};

struct Costs {
    uint16_t speedCmS = 25;
    uint16_t leftMs = 1200;
    uint16_t rightMs = 1200;
    uint16_t backMs = 2200;

    uint32_t turn(Heading from, Heading to) const;
};

class Solver {
public:
    Graph graph;
    Costs costs;
    Status status = RUNNING;
    uint8_t current = NONE;
    Heading heading = N;

    bool start(Pose pose, bool known, uint8_t goalId = NONE);
    Status step(Hardware& hardware);

private:
    bool knownMode = false;
    uint8_t goal = NONE;

    // Dijkstra ayarlama : nodelar icin state ve heading yani yon
    uint32_t dist[STATES];
    uint8_t first[STATES];
    uint8_t done[(STATES + 7) / 8];

    bool plan(Heading& direction);
    Status finish(Hardware& hardware, Status result);
};

} // namespace maze
