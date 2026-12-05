#include <iostream>
#include <vector>
#include <set>
#include <memory>
#include <cmath>
#include <climits>
#include <string>

using namespace std;

// ==========================================
// 1. Enums and Helper Types
// ==========================================
enum class Direction {
    UP,
    DOWN,
    IDLE
};

enum class DoorState {
    OPEN,
    CLOSED
};

string directionToString(Direction dir) {
    switch (dir) {
        case Direction::UP:   return "UP";
        case Direction::DOWN: return "DOWN";
        case Direction::IDLE: return "IDLE";
        default:              return "UNKNOWN";
    }
}

// ==========================================
// 2. Door Component
// ==========================================
class Door {
private:
    DoorState state;

public:
    Door() : state(DoorState::CLOSED) {}

    DoorState getState() const {
        return state;
    }

    void open() {
        state = DoorState::OPEN;
    }

    void close() {
        state = DoorState::CLOSED;
    }
};

// ==========================================
// 3. Elevator Request
// ==========================================
class ElevatorRequest {
public:
    int floor;
    Direction direction;

    ElevatorRequest(int floor, Direction direction) {
        this->floor = floor;
        this->direction = direction;
    }
};

// ==========================================
// 4. Elevator Car (Core LOOK / SCAN Logic)
// ==========================================
class Elevator {
private:
    int id;
    int currentFloor;
    Direction direction;
    Door door;
    set<int> pendingStops;

public:
    Elevator(int id, int initialFloor = 0) {
        this->id = id;
        this->currentFloor = initialFloor;
        this->direction = Direction::IDLE;
    }

    int getId() const {
        return id;
    }

    int getCurrentFloor() const {
        return currentFloor;
    }

    Direction getDirection() const {
        return direction;
    }

    DoorState getDoorState() const {
        return door.getState();
    }

    void addStop(int floor) {
        pendingStops.insert(floor);
        cout << "[Elevator " << id << "] Added stop at floor " << floor << "\n";
    }

    bool hasPendingStops() const {
        return !pendingStops.empty();
    }

    bool isBusy() const {
        return !pendingStops.empty() || door.getState() == DoorState::OPEN;
    }

    // Simulate one movement step
    void step() {
        // 1. If door is open, close it first
        if (door.getState() == DoorState::OPEN) {
            door.close();
            cout << "[Elevator " << id << "] Door closed at floor " << currentFloor << "\n";
            return;
        }

        // 2. Check whether current floor is a destination
        auto it = pendingStops.find(currentFloor);
        if (it != pendingStops.end()) {
            pendingStops.erase(it);
            door.open();
            cout << "[Elevator " << id << "] Stopped at floor " << currentFloor 
                 << " -> Door OPENED\n";
            return;
        }

        // 3. If idle, determine which direction to move
        if (direction == Direction::IDLE) {
            if (pendingStops.empty()) {
                return;
            }

            int nextFloor = *pendingStops.begin();
            if (nextFloor > currentFloor) {
                direction = Direction::UP;
            } else {
                direction = Direction::DOWN;
            }
        }

        // 4. If moving UP but no stops exist above, reverse direction if necessary
        if (direction == Direction::UP) {
            auto itUpper = pendingStops.upper_bound(currentFloor);
            if (itUpper == pendingStops.end()) {
                if (pendingStops.empty()) {
                    direction = Direction::IDLE;
                    return;
                }
                direction = Direction::DOWN;
            }
        }
        // 5. If moving DOWN but no stops exist below, reverse direction if necessary
        else if (direction == Direction::DOWN) {
            auto itLower = pendingStops.lower_bound(currentFloor);
            if (itLower == pendingStops.begin()) {
                if (pendingStops.empty()) {
                    direction = Direction::IDLE;
                    return;
                }
                direction = Direction::UP;
            }
        }

        // 6. Move one floor
        if (direction == Direction::UP) {
            currentFloor++;
        } else if (direction == Direction::DOWN) {
            currentFloor--;
        }

        cout << "[Elevator " << id << "] Moved to floor " << currentFloor 
             << " (Direction: " << directionToString(direction) << ")\n";

        // 7. Open door if we reached a requested floor
        it = pendingStops.find(currentFloor);
        if (it != pendingStops.end()) {
            pendingStops.erase(it);
            door.open();
            cout << "[Elevator " << id << "] Stopped at floor " << currentFloor 
                 << " -> Door OPENED\n";
        }

        // 8. If all requests are completed, become idle
        if (pendingStops.empty() && door.getState() == DoorState::CLOSED) {
            direction = Direction::IDLE;
        }
    }
};

// ==========================================
// 5. Dispatcher (Strategy Pattern)
// ==========================================
class IDispatcher {
public:
    virtual ~IDispatcher() = default;
    virtual shared_ptr<Elevator> selectElevator(
        const vector<shared_ptr<Elevator>>& elevators,
        const ElevatorRequest& request) = 0;
};

// Nearest Car Dispatcher with direction awareness
class NearestElevatorDispatcher : public IDispatcher {
public:
    shared_ptr<Elevator> selectElevator(
        const vector<shared_ptr<Elevator>>& elevators,
        const ElevatorRequest& request) override 
    {
        shared_ptr<Elevator> bestElevator = nullptr;
        int minCost = INT_MAX;

        for (const auto& elevator : elevators) {
            int cost = calculateCost(elevator, request);
            if (cost < minCost) {
                minCost = cost;
                bestElevator = elevator;
            }
        }
        return bestElevator;
    }

private:
    int calculateCost(const shared_ptr<Elevator>& elevator, const ElevatorRequest& req) {
        int curFloor = elevator->getCurrentFloor();
        Direction curDir = elevator->getDirection();
        int dist = abs(curFloor - req.floor);

        // Case 1: Elevator is idle (instant candidate)
        if (curDir == Direction::IDLE) {
            return dist;
        }

        // Case 2: Elevator is already heading towards the request floor in the same direction
        if (curDir == req.direction) {
            if ((curDir == Direction::UP && req.floor >= curFloor) ||
                (curDir == Direction::DOWN && req.floor <= curFloor)) {
                return dist;
            }
        }

        // Case 3: Moving away or in opposite direction -> assign heavy penalty
        return dist + 100;
    }
};

// ==========================================
// 6. Elevator System (Facade Controller)
// ==========================================
class ElevatorSystem {
private:
    vector<shared_ptr<Elevator>> elevators;
    unique_ptr<IDispatcher> dispatcher;
    int totalFloors;

public:
    ElevatorSystem(int numElevators, int floors, unique_ptr<IDispatcher> disp)
        : totalFloors(floors), dispatcher(move(disp)) 
    {
        for (int i = 0; i < numElevators; ++i) {
            elevators.push_back(make_shared<Elevator>(i + 1, 0));
        }
    }

    // External Request (e.g., Hallway button pressed)
    void requestElevator(int floor, Direction direction) {
        if (floor < 0 || floor >= totalFloors) {
            cout << "Invalid floor requested: " << floor << "\n";
            return;
        }

        cout << "\n>>> External Request received: Floor " << floor 
             << " (" << directionToString(direction) << ") <<<\n";

        ElevatorRequest req(floor, direction);
        auto assignedElevator = dispatcher->selectElevator(elevators, req);

        if (assignedElevator) {
            cout << ">>> Dispatched Elevator " << assignedElevator->getId() 
                 << " to handle floor " << floor << " <<<\n";
            assignedElevator->addStop(floor);
        }
    }

    // Internal Request (e.g., Button pressed inside elevator cabin)
    void selectDestination(int elevatorId, int destinationFloor) {
        if (destinationFloor < 0 || destinationFloor >= totalFloors) {
            cout << "Invalid destination floor: " << destinationFloor << "\n";
            return;
        }

        for (auto& elevator : elevators) {
            if (elevator->getId() == elevatorId) {
                cout << "\n>>> Internal Request: Inside Elevator " << elevatorId 
                     << " -> Destination Floor " << destinationFloor << " <<<\n";
                elevator->addStop(destinationFloor);
                return;
            }
        }
        cout << "Elevator ID " << elevatorId << " not found!\n";
    }

    // Step simulation across all elevator cars
    void step() {
        for (auto& elevator : elevators) {
            if (elevator->isBusy()) {
                elevator->step();
            }
        }
    }

    // Run simulation loop until all elevators finish all requests
    void simulate(int maxTicks = 30) {
        int tick = 1;
        while (tick <= maxTicks) {
            bool anyBusy = false;
            for (const auto& el : elevators) {
                if (el->isBusy()) {
                    anyBusy = true;
                    break;
                }
            }

            if (!anyBusy) {
                cout << "\n[Simulation] All elevators are IDLE. Requests complete!\n";
                break;
            }

            cout << "\n---------------- [ TICK " << tick++ << " ] ----------------\n";
            step();
        }
    }
};

// ==========================================
// 7. Main Function for Testing
// ==========================================
int main() {
    cout << "========================================\n";
    cout << "   ELEVATOR SYSTEM SIMULATION (C++)    \n";
    cout << "========================================\n";

    // Setup building with 2 elevators and 10 floors (0 to 9)
    auto dispatcher = make_unique<NearestElevatorDispatcher>();
    ElevatorSystem system(2, 10, move(dispatcher));

    // Scenario 1: External Hallway Calls
    // Passenger A is on Floor 3, presses UP
    system.requestElevator(3, Direction::UP);

    // Passenger B is on Floor 7, presses DOWN
    system.requestElevator(7, Direction::DOWN);

    // Run simulation for 4 ticks
    for (int t = 1; t <= 4; ++t) {
        cout << "\n---------------- [ TICK " << t << " ] ----------------\n";
        system.step();
    }

    // Scenario 2: Passenger enters Elevator 1 at Floor 3 and presses Floor 6
    system.selectDestination(1, 6);

    // Let the remaining simulation run until all passengers are served
    system.simulate(25);

    return 0;
}
