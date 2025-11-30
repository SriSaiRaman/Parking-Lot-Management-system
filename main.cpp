#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <chrono>

// --- ENUMS ---
enum class VehicleType { MOTORCYCLE, CAR, TRUCK };
enum class SpotType { SMALL, COMPACT, LARGE };

// --- 1. ABSTRACTION & INHERITANCE (Vehicle Hierarchy) ---
class Vehicle {
protected:
    std::string licensePlate;
    VehicleType type;
public:
    Vehicle(std::string plate, VehicleType t) : licensePlate(plate), type(t) {}
    virtual ~Vehicle() = default; // Virtual Destructor
    VehicleType getType() const { return type; }
    std::string getPlate() const { return licensePlate; }
};

class Car : public Vehicle {
public:
    Car(std::string plate) : Vehicle(plate, VehicleType::CAR) {}
};

class Truck : public Vehicle {
public:
    Truck(std::string plate) : Vehicle(plate, VehicleType::TRUCK) {}
};

// --- 2. ENCAPSULATION (Spot Class) ---
class ParkingSpot {
private:
    int id;
    SpotType type;
    bool isFree;
    std::shared_ptr<Vehicle> currentVehicle; // Smart Pointer

public:
    ParkingSpot(int id, SpotType type) : id(id), type(type), isFree(true) {}

    bool isAvailable() const { return isFree; }
    SpotType getType() const { return type; }
    int getId() const { return id; }

    // Encapsulated State Change
    void park(std::shared_ptr<Vehicle> v) {
        currentVehicle = v;
        isFree = false;
    }

    void unpark() {
        currentVehicle = nullptr;
        isFree = true;
    }
};

// --- 3. ENTITY (Ticket) ---
struct Ticket {
    std::string id;
    long entryTime; // Unix Timestamp
    std::shared_ptr<ParkingSpot> spot;

    Ticket(std::shared_ptr<ParkingSpot> s) : spot(s) {
        using namespace std::chrono;
        entryTime = duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
        id = std::to_string(entryTime) + "_" + std::to_string(s->getId());
    }
};

// --- 4. STRATEGY PATTERN (Pricing Logic) ---
class PricingStrategy {
public:
    virtual double calculatePrice(long entryTime) = 0; // Pure Virtual Function
    virtual ~PricingStrategy() = default;
};

class HourlyStrategy : public PricingStrategy {
public:
    double calculatePrice(long entryTime) override {
        // Simplified logic: $4 per hour
        return 4.0; 
    }
};

// --- 5. CONTROLLER (The System) ---
class ParkingLotSystem {
private:
    std::vector<std::shared_ptr<ParkingSpot>> spots;
    std::unordered_map<std::string, std::shared_ptr<Ticket>> activeTickets;
    std::shared_ptr<PricingStrategy> pricingStrategy;
    std::mutex mtx; // For Thread Safety

public:
    ParkingLotSystem(std::shared_ptr<PricingStrategy> strategy) : pricingStrategy(strategy) {}

    void addSpot(std::shared_ptr<ParkingSpot> spot) {
        spots.push_back(spot);
    }

    // --- POLYMORPHISM in action ---
    std::shared_ptr<Ticket> parkVehicle(std::shared_ptr<Vehicle> vehicle) {
        std::lock_guard<std::mutex> lock(mtx); // Concurrency Handling

        for (auto& spot : spots) {
            // Logic: Truck needs Large, Car needs Compact
            if (spot->isAvailable() && canPark(spot->getType(), vehicle->getType())) {
                spot->park(vehicle);
                auto ticket = std::make_shared<Ticket>(spot);
                activeTickets[ticket->id] = ticket;
                std::cout << "Parked " << vehicle->getPlate() << " @ Spot " << spot->getId() << "\n";
                return ticket;
            }
        }
        std::cout << "Parking Full!\n";
        return nullptr;
    }

    void exitVehicle(std::string ticketId) {
        std::lock_guard<std::mutex> lock(mtx);
        
        if (activeTickets.find(ticketId) != activeTickets.end()) {
            auto ticket = activeTickets[ticketId];
            double price = pricingStrategy->calculatePrice(ticket->entryTime);
            
            std::cout << "Ticket " << ticketId << " Payment: $" << price << "\n";
            ticket->spot->unpark();
            activeTickets.erase(ticketId);
        }
    }

private:
    bool canPark(SpotType sType, VehicleType vType) {
        if (vType == VehicleType::TRUCK && sType == SpotType::LARGE) return true;
        if (vType == VehicleType::CAR && (sType == SpotType::COMPACT || sType == SpotType::LARGE)) return true;
        return false;
    }
};

int main() {
    auto strategy = std::make_shared<HourlyStrategy>();
    ParkingLotSystem lot(strategy);

    lot.addSpot(std::make_shared<ParkingSpot>(1, SpotType::COMPACT));
    lot.addSpot(std::make_shared<ParkingSpot>(2, SpotType::LARGE));

    auto car = std::make_shared<Car>("KA-01-123");
    auto truck = std::make_shared<Truck>("TN-99-999");

    auto t1 = lot.parkVehicle(car);
    auto t2 = lot.parkVehicle(truck);

    if(t1) lot.exitVehicle(t1->id);
    
    return 0;
}
