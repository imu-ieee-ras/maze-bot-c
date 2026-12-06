#include "maze_solver.h"
#include <string.h>

namespace maze {

static Heading opposite(Heading heading) {
    return Heading((heading + 2) % 4);
}

static uint8_t bit(Heading heading) {
    return uint8_t(1u << heading);
}

// graf duzenleme

uint8_t Graph::locate(int16_t x, int16_t y) const {
    for (uint8_t i = 0; i < count; ++i) {
        if (nodes[i].x == x && nodes[i].y == y) {
            return i;
        }
    }
    return NONE;
}

uint8_t Graph::add(int16_t x, int16_t y) {
    uint8_t nodeId = locate(x, y);
    if (nodeId != NONE) {
        return nodeId;
    }
    if (count == MAX_NODES) {
        return NONE;
    }

    nodeId = count++;
    Node& node = nodes[nodeId];
    memset(&node, 0, sizeof(node));
    node.x = x;
    node.y = y;
    memset(node.next, NONE, sizeof(node.next));
    return nodeId;
}

bool Graph::mark(uint8_t nodeId, Heading direction, Edge edge) {
    if (nodeId >= count || direction > W || edge > OPEN) {
        return false;
    }
    if (edge == UNKNOWN) {
        return true;
    }

    Node& node = nodes[nodeId];
    uint8_t mask = bit(direction);
    // olan haritada olmayan gozlemleri alma
    if ((node.known & mask) && bool(node.open & mask) != (edge == OPEN)) {
        return false;
    }

    node.known |= mask;
    if (edge == OPEN) {
        node.open |= mask;
    }
    return true;
}

bool Graph::link(uint8_t from, Heading direction, uint8_t to, uint16_t length) {
    if (from >= count || to >= count || from == to || direction > W || !length) {
        return false;
    }

    Heading reverse = opposite(direction);
    Node& source = nodes[from];
    Node& destination = nodes[to];

    // ikiyonlu baglantida iki yeri de doğrula
    if (source.next[direction] != NONE &&
        (source.next[direction] != to || source.length[direction] != length)) {
        return false;
    }
    if (destination.next[reverse] != NONE &&
        (destination.next[reverse] != from || destination.length[reverse] != length)) {
        return false;
    }
    if (((source.known & bit(direction)) && !(source.open & bit(direction))) ||
        ((destination.known & bit(reverse)) && !(destination.open & bit(reverse)))) {
        return false;
    }

    mark(from, direction, OPEN);
    mark(to, reverse, OPEN);
    source.next[direction] = to;
    destination.next[reverse] = from;
    source.length[direction] = length;
    destination.length[reverse] = length;
    return true;
}

uint32_t Costs::turn(Heading from, Heading to) const {
    switch ((to + 4 - from) % 4) {
        case 1: return rightMs;
        case 2: return backMs;
        case 3: return leftMs;
        default: return 0;
    }
}

// navigasyon baslangici

bool Solver::start(Pose pose, bool known, uint8_t goalId) {
    status = FAULT;
    if (pose.heading > W || !costs.speedCmS) {
        return false;
    }

    knownMode = known;
    goal = goalId;
    if (!knownMode) {
        graph.count = 0;
        goal = NONE;
    } else {
        if (!graph.count || (goal != NONE && goal >= graph.count)) {
            return false;
        }
        for (uint8_t i = 0; i < graph.count; ++i) {
            Node& node = graph.nodes[i];
            node.visited = false;
            // bilinen harita kesfedilmemis yer tutamaz
            for (uint8_t d = 0; d < 4; ++d) {
                if ((node.open & (1u << d)) && node.next[d] == NONE) {
                    return false;
                }
            }
        }
    }

    current = knownMode ? graph.locate(pose.x, pose.y) : graph.add(pose.x, pose.y);
    heading = pose.heading;
    if (current == NONE) {
        return false;
    }

    // baslangic kapali ya da maze disi
    if (!knownMode) {
        graph.mark(current, opposite(heading), WALL);
    }
    status = RUNNING;
    return true;
}

// Orientation-aware Dijkstra and frontier selection. orientation aware dijkstra ve frontier selection algoritması sectim
// her state boyle nodeId * 4 + heading. (heading=yon)

bool Solver::plan(Heading& direction) {
    const uint8_t totalStates = graph.count * 4;
    const uint8_t root = current * 4 + heading;

    memset(done, 0, sizeof(done));
    memset(first, NONE, sizeof(first));
    for (uint8_t s = 0; s < totalStates; ++s) {
        dist[s] = UINT32_MAX;
    }
    dist[root] = 0;

    uint32_t bestCost = UINT32_MAX;
    uint8_t bestDirection = NONE;

    for (uint8_t iteration = 0; iteration < totalStates; ++iteration) {
        // gidilmemis ve degeri en kucuk yere git
        uint8_t state = NONE;
        uint32_t lowestCost = UINT32_MAX;
        for (uint8_t j = 0; j < totalStates; ++j) {
            bool settled = done[j / 8] & (1u << (j % 8));
            if (!settled && dist[j] < lowestCost) {
                state = j;
                lowestCost = dist[j];
            }
        }
        if (state == NONE || lowestCost > bestCost) {
            break;
        }

        done[state / 8] |= 1u << (state % 8);
        uint8_t nodeId = state / 4;
        Heading facing = Heading(state % 4);
        const Node& node = graph.nodes[nodeId];

        // bilinen haritada direkt en kucuk yeri bul
        bool target = (goal != NONE && nodeId == goal) ||
                      (goal == NONE && !node.visited);
        if (knownMode && target && first[state] != NONE && lowestCost < bestCost) {
            bestCost = lowestCost;
            bestDirection = first[state];
        }

        for (uint8_t d = 0; d < 4; ++d) {
            Heading outgoing = Heading(d);
            if (!(node.open & bit(outgoing))) {
                continue;
            }

            uint32_t cost = lowestCost + costs.turn(facing, outgoing);
            uint8_t neighbor = node.next[d];
            uint8_t initialDirection = (state == root) ? d : first[state];

            // bilinmeyen haritada frontiere ekliyoz komsuları
            // cozulmemis koridor uzunlugu eklenmiyo costa
            if (neighbor == NONE) {
                if (!knownMode && cost < bestCost) {
                    bestCost = cost;
                    bestDirection = initialDirection;
                }
                continue;
            }

            // travel timeup ı yuvarla
            cost += (uint32_t(node.length[d]) * 1000u + costs.speedCmS - 1)
                    / costs.speedCmS;
            uint8_t nextState = neighbor * 4 + d;
            if (cost < dist[nextState]) {
                dist[nextState] = cost;
                first[nextState] = initialDirection;
            }
        }
    }

    if (bestDirection == NONE) {
        return false;
    }
    direction = Heading(bestDirection);
    return true;
}

Status Solver::finish(Hardware& hardware, Status result) {
    hardware.stop();
    status = result;
    return status;
}

// dec pointler arası navigasyon adımı (step)

Status Solver::step(Hardware& hardware) {
    if (status != RUNNING) {
        return status;
    }

    Observation observation;
    if (!hardware.observe(observation)) {
        return finish(hardware, FAULT);
    }
    if (observation.left == UNKNOWN || observation.front == UNKNOWN ||
        observation.right == UNKNOWN) {
        return finish(hardware, FAULT);
    }

    Heading left = Heading((heading + 3) % 4);
    Heading right = Heading((heading + 1) % 4);
    if (!graph.mark(current, left, observation.left) ||
        !graph.mark(current, heading, observation.front) ||
        !graph.mark(current, right, observation.right)) {
        return finish(hardware, FAULT);
    }

    graph.nodes[current].visited = true;
    if (observation.exit || (knownMode && goal == current)) {
        return finish(hardware, FOUND);
    }

    Heading direction;
    if (!plan(direction)) {
        return finish(hardware, EXHAUSTED);
    }

    Arrival arrival;
    uint8_t expected = graph.nodes[current].next[direction];
    if (!hardware.traverse(direction, arrival) ||
        arrival.pose.heading != direction || !arrival.distanceCm) {
        return finish(hardware, FAULT);
    }

    // bilinen bir node u tekrar kullan (eger zaten kayıtlıysa memory optiiastion icin)
    uint8_t destination = graph.locate(arrival.pose.x, arrival.pose.y);
    if (expected != NONE) {
        if (destination != expected) {
            return finish(hardware, FAULT);
        }
    } else {
        if (knownMode) {
            return finish(hardware, FAULT);
        }
        if (destination == NONE) {
            destination = graph.add(arrival.pose.x, arrival.pose.y);
        }
        if (destination == NONE ||
            !graph.link(current, direction, destination, arrival.distanceCm)) {
            return finish(hardware, FAULT);
        }
    }

    current = destination;
    heading = direction;
    return status;
}

} // sivasspor
