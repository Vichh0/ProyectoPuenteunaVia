// Proyecto 1 - Puente de 1 Carril
// Oscar Montecinos y Vicente Castillo
#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <semaphore>
#include <chrono>

using namespace std;

// Semáforo para controlar acceso al puente (máximo 1 auto a la vez)
counting_semaphore<1> semaforopuente(1);

// Clase base para autos
class Car {
public:
    int id;
    Car(int id) : id(id) {}
    virtual ~Car() {}
    virtual void cruzarPuente() = 0;
};

class NorthCar : public Car {
public:
    NorthCar(int id) : Car(id) {}
    void cruzarPuente() override {
        cout << "Auto del Norte " << id << " cruzando el puente hacia el Sur" << endl;
    }
};

class SouthCar : public Car {
public:
    SouthCar(int id) : Car(id) {}
    void cruzarPuente() override {
        cout << "Auto del Sur " << id << " cruzando el puente hacia el Norte" << endl;
    }
};

class Restriction {
public:
    int T; // Tiempo en segundos
    chrono::steady_clock::time_point startTime;
    Restriction(int t) : T(t), startTime(chrono::steady_clock::now()) {}

    void reset() {
        startTime = chrono::steady_clock::now();
    }

    bool tiempoExcedido() {
        auto ahora = chrono::steady_clock::now();
        auto transcurrido = chrono::duration_cast<chrono::seconds>(ahora - startTime).count();
        return transcurrido >= T;
    }
};

class SimulationBridge {
    vector<thread> carThreads;
    mutex mtx;
    int K;
    int T;
    int llegadaNorte;
    int llegadaSur;
    int norteEsperando = 0;
    int surEsperando = 0;
    bool direccionNorte = true; // true: Norte, false: Sur

    Restriction Norte;
    Restriction Sur;

public:
    SimulationBridge(int K, int T, int llegadaNorte, int llegadaSur)
        : K(K), T(T), llegadaNorte(llegadaNorte), llegadaSur(llegadaSur), Norte(T), Sur(T) {}

    void autoLlega(Car* car, bool esNorte) {
        {
            lock_guard<mutex> lock(mtx);
            if (esNorte) norteEsperando++;
            else surEsperando++;
        }

        // Espera a que sea su turno de cruzar
        while (true) {
            {
                lock_guard<mutex> lock(mtx);
                if ((direccionNorte == esNorte) &&
                    ((esNorte && norteEsperando <= K) || (!esNorte && surEsperando <= K))) {
                    break;
                }
            }
            this_thread::sleep_for(chrono::milliseconds(10));
        }

        semaforopuente.acquire();
        car->cruzarPuente();
        semaforopuente.release();

        {
            lock_guard<mutex> lock(mtx);
            if (esNorte) norteEsperando--;
            else surEsperando--;
        }
    }

    void run() {
        int totalNorte = 0, totalSur = 0;
        int id = 0;
        bool autosDisponibles = true;
        Norte.reset();
        Sur.reset();
        while (autosDisponibles) {
            // Evitar crasheos por límite de threads
            if (carThreads.size() > std::thread::hardware_concurrency() * 10) {
                std::cerr << "Demasiados hilos creados, esperando recursos disponibles..." << std::endl;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
            if ((direccionNorte && totalNorte < K) || (!direccionNorte && totalSur < K)) {
                if (direccionNorte && totalNorte < K) {
                    carThreads.emplace_back([this, id]() {
                        NorthCar car(id);
                        autoLlega(&car, true);
                    });
                    totalNorte++;
                } else if (!direccionNorte && totalSur < K) {
                    carThreads.emplace_back([this, id]() {
                        SouthCar car(id);
                        autoLlega(&car, false);
                    });
                    totalSur++;
                }
                id++;
            } else {
                // No hay más autos para crear en esta dirección
                autosDisponibles = (totalNorte < K) || (totalSur < K);
            }

            // Cambiar dirección si lote completado
            {
                /*
                lock_guard<mutex> lock(mtx);
                if (direccionNorte && (totalNorte % K == 0) && totalNorte > 0) {
                    direccionNorte = false;
                } else if (!direccionNorte && (totalSur % K == 0) && totalSur > 0) {
                    direccionNorte = true;
                }*/
               lock_guard<mutex> lock(mtx);
                if (direccionNorte && Norte.tiempoExcedido()) {
                    direccionNorte = false;
                    Sur.reset();
                } else if (!direccionNorte && Sur.tiempoExcedido()) {
                    direccionNorte = true;
                    Norte.reset();
                }
            }

            // Simular llegada de autos según tasa
            if (autosDisponibles) {
                this_thread::sleep_for(chrono::milliseconds(direccionNorte ? 1000 / llegadaNorte : 1000 / llegadaSur));
            }
        }

        for (auto& t : carThreads) {
            if (t.joinable()) t.join();
        }
        cout << "Todos los autos han cruzado el puente exitosamente." << endl;
    }
};

int main() {
    int K = 25; // Límite de lote
    int T; // Tiempo en segundos para cambiar de lote
    int llegadaNorte = 6; // Vehículos por segundo desde el Norte
    int llegadaSur = 3; // Vehículos por segundo desde el Sur
     cout << "Ingrese el tiempo T (en segundos) para cambiar de lote: ";
    cin >> T;
    SimulationBridge simulation(K, T, llegadaNorte, llegadaSur);
    simulation.run();
    return 0;
}
