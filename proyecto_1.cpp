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
    int id; // Identificador único del auto
    Car(int id) : id(id) {}
    virtual ~Car() {}
    // Método virtual para cruzar el puente, implementado por las clases derivadas
    virtual void cruzarPuente() = 0;
};

// Clase para autos que vienen del Norte
class NorthCar : public Car {
public:
    NorthCar(int id) : Car(id) {}
    void cruzarPuente() override {
        cout << "Auto del Norte " << id << " cruzando el puente hacia el Sur" << endl;
    }
};

// Clase para autos que vienen del Sur
class SouthCar : public Car {
public:
    SouthCar(int id) : Car(id) {}
    void cruzarPuente() override {
        cout << "Auto del Sur " << id << " cruzando el puente hacia el Norte" << endl;
    }
};

// Clase para manejar la restricción de tiempo en el lote
class Restriction {
public:
    int T; // Tiempo máximo en segundos para mantener el lote activo
    chrono::steady_clock::time_point startTime; // Momento en que inicia el lote

    Restriction(int t) : T(t), startTime(chrono::steady_clock::now()) {}

    // Reinicia el temporizador del lote
    void reset() {
        startTime = chrono::steady_clock::now();
    }

    // Verifica si el tiempo máximo del lote ha sido excedido
    bool tiempoExcedido() {
        auto ahora = chrono::steady_clock::now();
        auto transcurrido = chrono::duration_cast<chrono::seconds>(ahora - startTime).count();
        return transcurrido >= T;
    }
};

// Clase principal que simula el puente y controla los lotes
class SimulationBridge {
    vector<thread> carThreads; // Hilos de autos en tránsito
    mutex mtx; // Mutex para proteger variables compartidas
    int K; // Cantidad máxima de autos por lote
    int T; // Tiempo máximo por lote
    int llegadaNorte; // Autos por segundo desde el Norte
    int llegadaSur;   // Autos por segundo desde el Sur
    int norteEsperando = 0; // Autos esperando en el Norte
    int surEsperando = 0;   // Autos esperando en el Sur
    bool direccionNorte = true; // true: lote Norte activo, false: lote Sur activo

    Restriction Norte; // Restricción de tiempo para lote Norte
    Restriction Sur;   // Restricción de tiempo para lote Sur

public:
    // Constructor: inicializa parámetros y restricciones
    SimulationBridge(int K, int T, int llegadaNorte, int llegadaSur)
        : K(K), T(T), llegadaNorte(llegadaNorte), llegadaSur(llegadaSur), Norte(T), Sur(T) {}

    // Método para simular la llegada y cruce de un auto
    void autoLlega(Car* car, bool esNorte) {
        {
            lock_guard<mutex> lock(mtx);
            // Incrementa el contador de autos esperando según dirección
            if (esNorte) norteEsperando++;
            else surEsperando++;
        }

        // Espera hasta que sea su turno de cruzar el puente
        while (true) {
            {
                lock_guard<mutex> lock(mtx);
                // Solo puede cruzar si el lote de su dirección está activo y no se excede el límite de autos
                if ((direccionNorte == esNorte) &&
                    ((esNorte && norteEsperando <= K) || (!esNorte && surEsperando <= K))) {
                    break;
                }
            }
            this_thread::sleep_for(chrono::milliseconds(10)); // Espera breve antes de volver a intentar
        }

        // Cruza el puente (solo uno a la vez por el semáforo)
        semaforopuente.acquire();
        car->cruzarPuente();
        semaforopuente.release();

        {
            lock_guard<mutex> lock(mtx);
            // Decrementa el contador de autos esperando según dirección
            if (esNorte) norteEsperando--;
            else surEsperando--;
        }
    }

    // Método principal de la simulación
    void run() {
        int totalNorte = 0, totalSur = 0; // Contadores de autos que han cruzado por cada dirección
        int id = 0; // Identificador único para cada auto
        bool autosDisponibles = true; // Controla si se siguen generando autos
        Norte.reset(); // Inicializa el temporizador del lote Norte
        Sur.reset();   // Inicializa el temporizador del lote Sur

        while (autosDisponibles) {
            // Mostrar información de lote actual en pantalla
            int autosRestantes, tiempoRestante;
            if (direccionNorte) {
                // Calcula autos y tiempo restantes para el lote Norte
                autosRestantes = K - (totalNorte % K);
                auto ahora = chrono::steady_clock::now();
                tiempoRestante = T - chrono::duration_cast<chrono::seconds>(ahora - Norte.startTime).count();
                cout << "[NORTE] Autos restantes para cambio de lote: " << autosRestantes
                     << " | Segundos restantes: " << (tiempoRestante > 0 ? tiempoRestante : 0) << endl;
            } else {
                // Calcula autos y tiempo restantes para el lote Sur
                autosRestantes = K - (totalSur % K);
                auto ahora = chrono::steady_clock::now();
                tiempoRestante = T - chrono::duration_cast<chrono::seconds>(ahora - Sur.startTime).count();
                cout << "[SUR] Autos restantes para cambio de lote: " << autosRestantes
                     << " | Segundos restantes: " << (tiempoRestante > 0 ? tiempoRestante : 0) << endl;
            }

            // Evita crear demasiados hilos simultáneamente
            if (carThreads.size() > std::thread::hardware_concurrency() * 10) {
                std::cerr << "Demasiados hilos creados, esperando recursos disponibles..." << std::endl;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }

            // Genera autos en la dirección activa mientras no se exceda el límite de lote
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
                // Si ya no hay más autos para crear en la dirección actual, termina la simulación
                autosDisponibles = (totalNorte < K) || (totalSur < K);
            }

            // Cambia de lote si se cumple la restricción de cantidad o de tiempo
            {
                lock_guard<mutex> lock(mtx);
                // Si está activo el lote Norte y se cumple alguna restricción, cambia a Sur
                if (direccionNorte && ((totalNorte % K == 0 && totalNorte > 0) || Norte.tiempoExcedido())) {
                    direccionNorte = false;
                    Sur.reset();
                }
                // Si está activo el lote Sur y se cumple alguna restricción, cambia a Norte
                else if (!direccionNorte && ((totalSur % K == 0 && totalSur > 0) || Sur.tiempoExcedido())) {
                    direccionNorte = true;
                    Norte.reset();
                }
            }

            // Simula la llegada de autos según la tasa de cada dirección
            if (autosDisponibles) {
                this_thread::sleep_for(chrono::milliseconds(direccionNorte ? 1000 / llegadaNorte : 1000 / llegadaSur));
            }
        }

        // Espera a que todos los autos terminen de cruzar el puente
        for (auto& t : carThreads) {
            if (t.joinable()) t.join();
        }
        cout << "Todos los autos han cruzado el puente exitosamente." << endl;
    }
};

// Función principal: pide parámetros al usuario y ejecuta la simulación
int main() {
    int K = 20; // Límite de autos por lote (puedes cambiarlo si lo deseas)
    int T; // Tiempo en segundos para cambiar de lote
    int llegadaNorte = 6; // Autos por segundo desde el Norte
    int llegadaSur = 3;   // Autos por segundo desde el Sur

    cout << "Ingrese el tiempo T (en segundos) para cambiar de lote: ";
    cin >> T;

    SimulationBridge simulation(K, T, llegadaNorte, llegadaSur);
    simulation.run();
    return 0;
}
