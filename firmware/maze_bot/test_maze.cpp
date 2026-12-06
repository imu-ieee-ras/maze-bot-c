#include "maze_solver.h"
#include <cassert>
#include <iostream>

using namespace maze;

struct Mock : Hardware {
    Graph map;
    uint8_t at = 0;
    uint8_t goal = NONE;
    Heading face = E;
    bool stopped = false;
    bool fail = false;
    bool bad = false;
    unsigned moves = 0;
    unsigned turns = 0;
    uint32_t time = 0;
    Costs costs;
    Heading first = N;

    Edge read(Heading direction) {
        return map.nodes[at].next[direction] == NONE ? WALL : OPEN;
    }

    bool observe(Observation& observation) override {
        observation = {
            read(Heading((face + 3) % 4)),
            read(face),
            read(Heading((face + 1) % 4)),
            at == goal
        };
        if (bad) {
            observation.front = UNKNOWN;
        }
        return true;
    }

    bool traverse(Heading direction, Arrival& arrival) override {
        if (fail) {
            return false;
        }
        const Node& node = map.nodes[at];
        if (node.next[direction] == NONE) {
            return false;
        }
        if (moves == 0) {
            first = direction;
        }

        uint16_t length = node.length[direction];
        turns += (face != direction);
        time += costs.turn(face, direction)
              + (uint32_t(length) * 1000 + costs.speedCmS - 1) / costs.speedCmS;

        at = node.next[direction];
        face = direction;
        ++moves;
        arrival = {{map.nodes[at].x, map.nodes[at].y, direction}, length};
        return true;
    }

    void stop() override {
        stopped = true;
    }
};
//dikdortgen etrafinda 2 tane eşit uzaklıkta rotalar ve sonu olan bi koridor
Mock fixture() {
    Mock mock;
    Graph& graph = mock.map;
    graph.add(0, 0);
    graph.add(100, 0);
    graph.add(0, 50);
    graph.add(100, 50);
    graph.add(100, -30);

    assert(graph.link(0, E, 1, 100));
    assert(graph.link(0, N, 2, 50));
    assert(graph.link(1, N, 3, 50));
    assert(graph.link(2, E, 3, 100));
    assert(graph.link(1, S, 4, 30));
    mock.goal = 3;
    return mock;
}

Status run(Solver& solver, Mock& mock) {
    for (int i = 0; i < 200 && solver.status == RUNNING; ++i) {
        solver.step(mock);
    }
    assert(mock.stopped);
    return solver.status;
}

void testKnownMaze() {
    Mock mock = fixture();
    Solver solver;
    solver.graph = mock.map;
    assert(solver.start({0, 0, E}, true, 3));
    assert(run(solver, mock) == FOUND);
    assert(mock.first == E && mock.moves == 2);
    assert(mock.turns == 1 && mock.time == 7200);
    std::cout << "PASS known maze turn-aware shortest time\n";
}

void testUnknownMaze() {
    Mock mock = fixture();
    Solver solver;
    assert(solver.start({0, 0, E}, false));
    assert(run(solver, mock) == FOUND);
    assert(mock.first == E);
    std::cout << "PASS unknown maze straight preference and exit\n";
}

void testExhaustion() {
    Mock mock = fixture();
    mock.goal = NONE;
    Solver solver;
    assert(solver.start({0, 0, E}, false));
    assert(run(solver, mock) == EXHAUSTED);
    assert(solver.graph.count == 5);
    assert(mock.moves >= 5);
    std::cout << "PASS cycle closure, dead end and exhaustion\n";
}

void testUnknownExit() {
    Mock mock = fixture();
    mock.goal = 4;
    Solver solver;
    solver.graph = mock.map;
    assert(solver.start({0, 0, E}, true));
    assert(run(solver, mock) == FOUND);
    std::cout << "PASS known map unknown exit\n";
}

void testSensorFault() {
    Mock mock = fixture();
    mock.bad = true;
    Solver solver;
    assert(solver.start({0, 0, E}, false));
    assert(run(solver, mock) == FAULT && mock.moves == 0);
    std::cout << "PASS sensor fault\n";
}

void testMotionFault() {
    Mock mock = fixture();
    mock.fail = true;
    Solver solver;
    assert(solver.start({0, 0, E}, false));
    assert(run(solver, mock) == FAULT && solver.current == 0);
    std::cout << "PASS motion fault\n";
}

void testCapacity() {
    Graph graph;
    for (int i = 0; i < MAX_NODES; ++i) {
        assert(graph.add(i, 0) != NONE);
    }
    assert(graph.add(99, 0) == NONE);
    std::cout << "PASS capacity\n";
}

int main() {
    testKnownMaze();
    testUnknownMaze();
    testExhaustion();
    testUnknownExit();
    testSensorFault();
    testMotionFault();
    testCapacity();
    std::cout << "Host sizeof Solver: " << sizeof(Solver) << " bytes\n";
    return 0;
}
