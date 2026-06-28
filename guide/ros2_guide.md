# ROS 2 Praxisleitfaden — Topics, Services, Parameter und eigene C++-Nodes

> Zielgruppe: Embedded-/C++-Entwickler, die ROS 2 produktiv lernen wollen.
> Umgebung: **Ubuntu 24.04** unter **WSL2** (Windows 11).
> ROS-Distribution: **ROS 2 Jazzy Jalisco** (LTS, supported bis Mai 2029).
> Dauer: ca. 1 langer Nachmittag, wenn du alle Code-Teile selbst tippst.

---

## Vorwort — Wie dieser Guide funktioniert

Der Guide ist linear lesbar. Jeder Abschnitt baut auf dem vorhergehenden auf. Du solltest **die Kommandos selbst eintippen** statt nur zu kopieren — bei ROS 2 lernt man durch die typischen Fehler (vergessenes `source`, falsches Working Directory, kaputtes `colcon`-Cache) mehr als durch die Theorie.

**Konventionen:**

- `$ befehl` → in Terminal eintippen (das `$` nicht mittippen).
- Pfade relativ zu `~/ros2_ws` (dein ROS-Workspace).
- `[Terminal A]`, `[Terminal B]` → du brauchst regelmäßig 2–3 Terminals parallel. Empfehlung: `tmux` oder VS Code mit mehreren Terminal-Panes.
- 🔧 = Schritt, den du ausführen musst.
- 🧠 = Hintergrund / mentales Modell.
- ⚠️ = häufige Stolperfalle.

---

## Teil 0 — Setup auf WSL2

### 0.1 WSL2 vorbereiten

🔧 In **PowerShell als Administrator** prüfen, ob Ubuntu 24.04 schon läuft:

```powershell
wsl --list --verbose
```

Falls noch nicht vorhanden:

```powershell
wsl --install -d Ubuntu-24.04
```

Sicherstellen, dass WSL2 (nicht WSL1) verwendet wird:

```powershell
wsl --set-version Ubuntu-24.04 2
```

🔧 In WSL einloggen und System aktualisieren:

```bash
sudo apt update && sudo apt upgrade -y
sudo apt install -y locales curl gnupg2 lsb-release software-properties-common
```

🔧 Locale auf UTF-8 setzen (sonst meckert ROS bei manchen Tools):

```bash
sudo locale-gen en_US en_US.UTF-8
sudo update-locale LC_ALL=en_US.UTF-8 LANG=en_US.UTF-8
export LANG=en_US.UTF-8
```

### 0.2 ROS 2 Jazzy installieren

🔧 ROS-2-Repository freischalten (offizieller Weg über das `ros2-apt-source`-Paket):

```bash
sudo apt install -y software-properties-common
sudo add-apt-repository universe

export ROS_APT_SOURCE_VERSION=$(curl -s https://api.github.com/repos/ros-infrastructure/ros-apt-source/releases/latest | grep -F "tag_name" | awk -F\" '{print $4}')
curl -L -o /tmp/ros2-apt-source.deb "https://github.com/ros-infrastructure/ros-apt-source/releases/download/${ROS_APT_SOURCE_VERSION}/ros2-apt-source_${ROS_APT_SOURCE_VERSION}.$(. /etc/os-release && echo $VERSION_CODENAME)_all.deb"
sudo apt install -y /tmp/ros2-apt-source.deb
```

🔧 ROS 2 Desktop-Version (enthält rviz2, rqt, demo-Pakete):

```bash
sudo apt update
sudo apt install -y ros-jazzy-desktop ros-dev-tools
```

> Wenn du nur die Library brauchst (keine GUI), reicht `ros-jazzy-ros-base`. Für diesen Guide brauchst du Desktop wegen `turtlesim` und `rqt`.

### 0.3 Shell einrichten

🔧 ROS automatisch sourcen, damit du nicht in jedem Terminal nachladen musst:

```bash
echo "source /opt/ros/jazzy/setup.bash" >> ~/.bashrc
echo "source /usr/share/colcon_argcomplete/hook/colcon-argcomplete.bash" >> ~/.bashrc
source ~/.bashrc
```

🔧 Verifikation — die ROS-Umgebungsvariablen sollten gesetzt sein:

```bash
printenv | grep -i ROS
```

Erwartete Ausgabe enthält mindestens:

```
ROS_VERSION=2
ROS_PYTHON_VERSION=3
ROS_DISTRO=jazzy
```

### 0.4 Erster Smoke-Test

🔧 Demo-Talker/Listener starten:

```bash
# [Terminal A]
ros2 run demo_nodes_cpp talker
```

```bash
# [Terminal B]
ros2 run demo_nodes_cpp listener
```

Du solltest in Terminal B Zeilen sehen wie `I heard: [Hello World: 1]`. **Wenn das funktioniert, ist die Installation OK.**

⚠️ **WSL2-spezifische Stolperfalle:** ROS 2 nutzt standardmäßig **DDS-Discovery via Multicast (UDP)**. WSL2 hat eine eigene NAT-Bridge, die Multicast manchmal verschluckt. Symptom: Talker und Listener im **gleichen WSL-Terminal-Setup** funktionieren, aber sobald du parallel Windows-Tools laufen lässt oder über mehrere Maschinen kommunizieren willst, sehen sich die Nodes nicht. Lösungen:

1. Für einfache Setups (eine WSL-Instanz) ignorierbar — Multicast funktioniert lokal innerhalb der gleichen WSL-Distro normalerweise.
2. Bei Problemen DDS auf **Loopback** zwingen:

   ```bash
   export ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
   ```

3. Für Multi-Host-Setups: **Fast DDS Discovery Server** verwenden (Details siehe Teil 7.4).

### 0.5 Optional: GUI-Test (turtlesim)

🔧 Versuche:

```bash
ros2 run turtlesim turtlesim_node
```

Das Schildkröten-Fenster sollte sich öffnen. WSL2 (ab WSLg seit Windows 11) bringt X-Server out-of-the-box mit. Falls nicht: WSLg aktivieren (`wsl --update` in PowerShell).

---

## Teil 1 — Mentales Modell: Die ROS-2-Grundbegriffe

Bevor wir Code schreiben, eine kompakte Übersicht. **Wenn du SOME/IP, AUTOSAR ComM oder andere Service-orientierte Middleware kennst, wirst du die Parallelen sofort sehen** — ROS 2 ist konzeptuell sehr nahe an SOA/SDV-Architekturen.

### 1.1 Die Bausteine

| Begriff | Was ist es? | Analogie aus deiner Welt |
|---|---|---|
| **Node** | Eigenständiges Programm/Prozess, das mit anderen Nodes kommuniziert | AUTOSAR SW-Component / SDV-Microservice |
| **Topic** | Asynchroner Pub/Sub-Kanal mit festem Message-Typ | SOME/IP Event Group / DDS Topic (identisch — ROS 2 baut auf DDS auf) |
| **Service** | Synchroner Request/Response-Aufruf | SOME/IP Method Call / RPC |
| **Action** | Langläufiger Auftrag mit Feedback & Cancel | (kein direktes SOME/IP-Pendant; eher wie ein gRPC-Streaming-Call mit Steuerung) |
| **Parameter** | Konfigurationswert pro Node, zur Laufzeit lesbar/setzbar | AUTOSAR Configuration Parameter / Diagnose-DID |
| **Message / Interface** | Typdefinition (`.msg`, `.srv`, `.action`) | SOME/IP Datatype / ARXML Interface |
| **Package** | Versionierte Verpackungseinheit (CMake, Source, Launch) | AUTOSAR Module / Debian-Paket |
| **Workspace** | Ordnerstruktur mit allen Packages, gebaut durch `colcon` | Repo-Root mit `CMakePresets.json` etc. |

### 1.2 Wie kommunizieren Nodes physisch?

ROS 2 schreibt **kein** Protokoll vor — es nutzt **DDS (Data Distribution Service)** als Middleware. Standard-RMW (ROS Middleware) unter Jazzy ist **Fast DDS** (eProsima). Alternativ Cyclone DDS.

🧠 **Vergleich für dich:** SOME/IP über Ethernet hat Service-Discovery, Eventgroups, Subscribe/Notify und Methoden — DDS hat Topic-Discovery, Pub/Sub und QoS-Profile. Beides sind Service-orientierte Middlewares, die "wer-redet-wann-mit-wem" zur Laufzeit aushandeln. Wichtigste Unterschiede:

- **DDS macht alles über Multicast/Unicast UDP automatisch**, kein zentraler Broker, kein Master-Node (anders als ROS 1).
- **QoS ist deutlich reicher** als bei SOME/IP: Reliability (best_effort vs. reliable), Durability (volatile vs. transient_local), History (keep_last/keep_all), Deadline, Liveliness etc.
- **Discovery skaliert nicht beliebig** — bei >100 Nodes auf einem Netz hilft der Discovery Server (siehe 7.4).

### 1.3 Was du in welchem Fall nimmst

- **Periodisches Telemetrie-Update, mehrere Empfänger, kein Ack nötig** → **Topic**.
  Beispiel: Kameradaten, IMU, `cmd_vel`.
- **Einmaliger Befehl mit klarem Ergebnis, kurz dauernd** → **Service**.
  Beispiel: `set_calibration`, `get_robot_id`.
- **Langläufiger Auftrag mit Fortschritt und Abbruch** → **Action**.
  Beispiel: `move_to_pose`, `dock`.
- **Konfigurationswert, der zur Laufzeit gesetzt werden kann** → **Parameter**.
  Beispiel: `max_velocity`, `kp`, `frame_id`.

⚠️ **Anti-Pattern:** Services für Highrate-Daten verwenden (>10 Hz). Services blockieren den Caller bis Response da ist; nimm Topics.

---

## Teil 2 — CLI-Sandbox mit turtlesim

Bevor wir eigenen Code schreiben: **die CLI-Tools beherrschen lernen**. Das ist der größte Hebel zum effizienten Debuggen später.

🔧 Vorbereitung — drei Terminals öffnen, in jedem ist ROS gesourct.

### 2.1 Nodes inspizieren

```bash
# [Terminal A]
ros2 run turtlesim turtlesim_node
```

```bash
# [Terminal B]
ros2 run turtlesim turtle_teleop_key
```

Jetzt im Teleop-Terminal Pfeiltasten drücken — Schildkröte bewegt sich.

```bash
# [Terminal C]
ros2 node list
ros2 node info /turtlesim
```

`node info` zeigt dir alle Subscriber, Publisher, Services und Action-Server, die diese Node bereitstellt. **Das ist dein wichtigstes Introspektions-Kommando.**

### 2.2 Topics inspizieren

```bash
ros2 topic list                          # alle aktiven Topics
ros2 topic list -t                       # mit Typ-Info
ros2 topic info /turtle1/cmd_vel         # Publisher/Subscriber-Count
ros2 topic type /turtle1/cmd_vel         # Message-Typ
ros2 interface show geometry_msgs/msg/Twist   # Felder des Typs
ros2 topic echo /turtle1/pose            # Live-Daten ausgeben
ros2 topic hz /turtle1/pose              # Frequenz messen
ros2 topic bw /turtle1/pose              # Bandbreite messen
```

🔧 Schildkröte manuell von der CLI bewegen (ohne Teleop):

```bash
ros2 topic pub --rate 1 /turtle1/cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 1.0}, angular: {z: 0.5}}"
```

Erklärung: `pub --rate 1` publiziert 1 Hz auf das Topic mit dem angegebenen YAML-Inhalt.

### 2.3 Services inspizieren

```bash
ros2 service list
ros2 service list -t                     # mit Typ-Info
ros2 service type /spawn
ros2 interface show turtlesim/srv/Spawn
```

Die Ausgabe von `ros2 interface show turtlesim/srv/Spawn`:

```
float32 x
float32 y
float32 theta
string name
---
string name
```

Die `---` trennen **Request** (oben) von **Response** (unten). Das ist das grundlegende Format aller `.srv`-Dateien.

🔧 Eine zweite Schildkröte spawnen:

```bash
ros2 service call /spawn turtlesim/srv/Spawn \
  "{x: 2.0, y: 2.0, theta: 0.0, name: 'turtle2'}"
```

### 2.4 Parameter inspizieren

```bash
ros2 param list                                  # alle Parameter aller Nodes
ros2 param list /turtlesim
ros2 param get /turtlesim background_r
ros2 param set /turtlesim background_r 200
ros2 param describe /turtlesim background_r
ros2 param dump /turtlesim                       # YAML-Export
```

🔧 Probier: Hintergrundfarben ändern, dann `ros2 service call /clear std_srvs/srv/Empty` aufrufen, damit das Fenster neu gezeichnet wird.

### 2.5 Visualisierung: rqt_graph

```bash
rqt_graph
```

Zeigt dir den **ROS-Graph**: welche Nodes über welche Topics verbunden sind. Extrem hilfreich um zu sehen, ob deine Verkabelung im System stimmt.

---

## Teil 3 — Workspace und Package anlegen

### 3.1 Workspace erstellen

🔧 Ordnerstruktur und initialer Build:

```bash
mkdir -p ~/ros2_ws/src
cd ~/ros2_ws
colcon build
echo "source ~/ros2_ws/install/setup.bash" >> ~/.bashrc
source ~/.bashrc
```

🧠 **Was passiert hier?** `colcon` ist das Build-Tool für ROS 2 (Nachfolger von `catkin_make`). Es findet alle Packages unter `src/`, baut sie nach `build/` und legt das Installations-Layout in `install/` ab. Das `setup.bash` aus `install/` musst du sourcen, damit deine eigenen Nodes auffindbar werden.

### 3.2 Erstes Package erstellen

🔧 In den `src/`-Ordner gehen und ein C++-Package generieren:

```bash
cd ~/ros2_ws/src
ros2 pkg create --build-type ament_cmake \
                --license Apache-2.0 \
                --dependencies rclcpp std_msgs \
                my_first_pkg
```

Das erzeugt:

```
my_first_pkg/
├── CMakeLists.txt
├── include/my_first_pkg/
├── package.xml
└── src/
```

🧠 **`package.xml`** ist der ROS-Manifest (Dependencies, Maintainer, Lizenz). **`CMakeLists.txt`** ist das normale CMake-Build-Skript mit `ament_cmake`-Makros.

---

## Teil 4 — Eigene Publisher/Subscriber Node in C++

Ziel: zwei Nodes — einer sendet Zähler-Strings auf `/chatter`, der andere empfängt sie und logged.

### 4.1 Publisher-Node

🔧 Datei `~/ros2_ws/src/my_first_pkg/src/talker.cpp` mit folgendem Inhalt:

```cpp
// talker.cpp — minimal publisher
#include <chrono>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

using namespace std::chrono_literals;

class Talker : public rclcpp::Node
{
public:
  Talker() : Node("talker"), count_(0)
  {
    publisher_ = this->create_publisher<std_msgs::msg::String>("chatter", 10);
    timer_     = this->create_wall_timer(500ms, std::bind(&Talker::on_timer, this));
    RCLCPP_INFO(this->get_logger(), "Talker started, publishing on /chatter");
  }

private:
  void on_timer()
  {
    auto msg = std_msgs::msg::String();
    msg.data = "Hello ROS 2 — count: " + std::to_string(count_++);
    publisher_->publish(msg);
    RCLCPP_INFO(this->get_logger(), "Published: '%s'", msg.data.c_str());
  }

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
  std::size_t count_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<Talker>());
  rclcpp::shutdown();
  return 0;
}
```

🧠 **Wichtige Konzepte:**

- `rclcpp::Node` ist die Basisklasse jeder Node. Über Vererbung bekommst du Zugriff auf `create_publisher`, `create_subscription`, `create_service`, `declare_parameter` usw.
- **QoS-Tiefe `10`**: History-Queue. Wenn der Subscriber zu langsam ist, werden nach 10 ungelesenen Nachrichten alte verworfen (default ist `KeepLast`).
- `create_wall_timer` läuft unabhängig vom Simulationsclock — für Real-Robot meist OK; bei Gazebo lieber `create_timer` mit Clock.
- **`rclcpp::spin`** ist die Eventloop. Ohne Spin werden Callbacks (Timer, Subscriptions) nicht abgefeuert.

### 4.2 Subscriber-Node

🔧 Datei `~/ros2_ws/src/my_first_pkg/src/listener.cpp`:

```cpp
// listener.cpp — minimal subscriber
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/string.hpp"

class Listener : public rclcpp::Node
{
public:
  Listener() : Node("listener")
  {
    subscription_ = this->create_subscription<std_msgs::msg::String>(
      "chatter", 10,
      [this](const std_msgs::msg::String & msg) {
        RCLCPP_INFO(this->get_logger(), "Received: '%s'", msg.data.c_str());
      });
  }

private:
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr subscription_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<Listener>());
  rclcpp::shutdown();
  return 0;
}
```

🧠 Hier verwende ich eine **Lambda** als Callback — kürzer als `std::bind`. Beides ist gängig.

### 4.3 CMakeLists.txt anpassen

🔧 `~/ros2_ws/src/my_first_pkg/CMakeLists.txt` — die wichtigen Teile sollten so aussehen (Boilerplate auskommentiert):

```cmake
cmake_minimum_required(VERSION 3.8)
project(my_first_pkg)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

add_executable(talker src/talker.cpp)
ament_target_dependencies(talker rclcpp std_msgs)

add_executable(listener src/listener.cpp)
ament_target_dependencies(listener rclcpp std_msgs)

install(TARGETS talker listener
        DESTINATION lib/${PROJECT_NAME})

ament_package()
```

⚠️ **Häufiger Fehler:** Vergessenes `install(TARGETS ...)` — dann findet `ros2 run` deine Executable nicht, obwohl der Build durchläuft.

### 4.4 Bauen und Ausführen

🔧 Bauen — immer aus dem **Workspace-Root**:

```bash
cd ~/ros2_ws
colcon build --packages-select my_first_pkg --symlink-install
```

🧠 **`--symlink-install`** legt Symlinks statt Kopien an. Praktisch, weil du z.B. Launch-Files oder Python-Skripte ohne Rebuild ändern kannst. Bei C++-Quellcode brauchst du natürlich trotzdem einen Rebuild.

🔧 Im **neuen** Terminal (oder gleichen, dann erst sourcen):

```bash
source ~/ros2_ws/install/setup.bash
ros2 run my_first_pkg talker
```

🔧 In zweitem Terminal:

```bash
ros2 run my_first_pkg listener
```

🔧 In drittem Terminal — beobachten und debuggen:

```bash
ros2 topic echo /chatter
rqt_graph
```

### 4.5 Übung

1. Ändere die Frequenz von 500 ms auf 100 ms. Was passiert? Was zeigt `ros2 topic hz /chatter`?
2. Starte zwei Listener parallel. Bekommen beide alle Messages? (Antwort: ja, weil DDS Multi-Subscriber unterstützt.)
3. Stoppe den Talker. Bekommt der Listener das mit? Sieh nach mit `ros2 node info /listener`.

---

## Teil 5 — Service & Client in C++

Wir bauen einen klassischen `AddTwoInts`-Service. Das Interface gibt es bereits in `example_interfaces`, eigene Interfaces folgen in Teil 7.

### 5.1 Neues Package

```bash
cd ~/ros2_ws/src
ros2 pkg create --build-type ament_cmake \
                --license Apache-2.0 \
                --dependencies rclcpp example_interfaces \
                srv_demo
```

### 5.2 Service-Server

🔧 `~/ros2_ws/src/srv_demo/src/add_two_ints_server.cpp`:

```cpp
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "example_interfaces/srv/add_two_ints.hpp"

using AddTwoInts = example_interfaces::srv::AddTwoInts;

class AddServer : public rclcpp::Node
{
public:
  AddServer() : Node("add_two_ints_server")
  {
    service_ = this->create_service<AddTwoInts>(
      "add_two_ints",
      std::bind(&AddServer::handle, this,
                std::placeholders::_1, std::placeholders::_2));
    RCLCPP_INFO(this->get_logger(), "Ready to add two ints.");
  }

private:
  void handle(const std::shared_ptr<AddTwoInts::Request>  req,
                    std::shared_ptr<AddTwoInts::Response> res)
  {
    res->sum = req->a + req->b;
    RCLCPP_INFO(this->get_logger(),
                "Incoming: a=%ld b=%ld -> sum=%ld",
                req->a, req->b, res->sum);
  }

  rclcpp::Service<AddTwoInts>::SharedPtr service_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<AddServer>());
  rclcpp::shutdown();
  return 0;
}
```

### 5.3 Service-Client

🔧 `~/ros2_ws/src/srv_demo/src/add_two_ints_client.cpp`:

```cpp
#include <chrono>
#include <memory>
#include <cstdlib>

#include "rclcpp/rclcpp.hpp"
#include "example_interfaces/srv/add_two_ints.hpp"

using namespace std::chrono_literals;
using AddTwoInts = example_interfaces::srv::AddTwoInts;

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  if (argc != 3) {
    RCLCPP_ERROR(rclcpp::get_logger("client"), "Usage: client <a> <b>");
    return 1;
  }

  auto node   = rclcpp::Node::make_shared("add_two_ints_client");
  auto client = node->create_client<AddTwoInts>("add_two_ints");

  // Wait until server is available
  while (!client->wait_for_service(1s)) {
    if (!rclcpp::ok()) {
      RCLCPP_ERROR(node->get_logger(), "Interrupted while waiting for service.");
      return 1;
    }
    RCLCPP_INFO(node->get_logger(), "Service not available, waiting...");
  }

  auto request = std::make_shared<AddTwoInts::Request>();
  request->a = std::atoll(argv[1]);
  request->b = std::atoll(argv[2]);

  auto future = client->async_send_request(request);

  if (rclcpp::spin_until_future_complete(node, future) ==
      rclcpp::FutureReturnCode::SUCCESS)
  {
    RCLCPP_INFO(node->get_logger(), "Sum = %ld", future.get()->sum);
  } else {
    RCLCPP_ERROR(node->get_logger(), "Service call failed.");
  }

  rclcpp::shutdown();
  return 0;
}
```

🧠 **Wichtig:**

- `async_send_request` blockiert **nicht** — du bekommst ein `std::shared_future` zurück.
- `spin_until_future_complete` läuft die Eventloop, bis die Antwort da ist. In einer "richtigen" Node mit weiteren Callbacks würdest du stattdessen einen Callback an die Future hängen.
- `wait_for_service` ist **essenziell** — wenn der Server noch nicht hochgefahren ist, schlägt der Call sonst stumm fehl.

### 5.4 CMakeLists.txt

🔧 Im `CMakeLists.txt` des `srv_demo`-Pakets:

```cmake
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(example_interfaces REQUIRED)

add_executable(server src/add_two_ints_server.cpp)
ament_target_dependencies(server rclcpp example_interfaces)

add_executable(client src/add_two_ints_client.cpp)
ament_target_dependencies(client rclcpp example_interfaces)

install(TARGETS server client
        DESTINATION lib/${PROJECT_NAME})
```

### 5.5 Bauen & Testen

```bash
cd ~/ros2_ws
colcon build --packages-select srv_demo --symlink-install
source install/setup.bash

# [Terminal A]
ros2 run srv_demo server

# [Terminal B]
ros2 run srv_demo client 17 25
# Erwartete Ausgabe: Sum = 42
```

🔧 Service auch von der CLI aus testen — das ist der Standardweg beim Debuggen:

```bash
ros2 service call /add_two_ints example_interfaces/srv/AddTwoInts "{a: 1, b: 2}"
```

---

## Teil 6 — Parameter in einer C++-Node

Parameter sind der saubere Weg, Konfiguration aus dem Code zu nehmen (Frame-IDs, PID-Gains, Sensor-Topics …). In ROS 2 sind sie **pro Node lokal** (nicht global wie bei ROS 1).

### 6.1 Statische und dynamische Parameter

🔧 Neue Datei `~/ros2_ws/src/my_first_pkg/src/param_demo.cpp`:

```cpp
// param_demo.cpp — Parameter mit Callback bei Änderung
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"

class ParamDemo : public rclcpp::Node
{
public:
  ParamDemo() : Node("param_demo")
  {
    // 1) Parameter mit Defaultwert und Beschreibung deklarieren
    rcl_interfaces::msg::ParameterDescriptor greeting_desc;
    greeting_desc.description = "What the node says when greeting.";
    this->declare_parameter<std::string>("greeting", "Hello world!", greeting_desc);

    rcl_interfaces::msg::ParameterDescriptor rate_desc;
    rate_desc.description       = "Logging period in milliseconds (50..5000).";
    rate_desc.integer_range.resize(1);
    rate_desc.integer_range[0].from_value = 50;
    rate_desc.integer_range[0].to_value   = 5000;
    rate_desc.integer_range[0].step       = 1;
    this->declare_parameter<int>("period_ms", 1000, rate_desc);

    // 2) Initiale Werte einlesen
    period_ms_ = this->get_parameter("period_ms").as_int();
    greeting_  = this->get_parameter("greeting").as_string();

    timer_ = this->create_wall_timer(
      std::chrono::milliseconds(period_ms_),
      [this]() { RCLCPP_INFO(this->get_logger(), "%s", greeting_.c_str()); });

    // 3) Callback für Parameter-Änderungen zur Laufzeit
    param_cb_handle_ = this->add_on_set_parameters_callback(
      [this](const std::vector<rclcpp::Parameter> & params)
      -> rcl_interfaces::msg::SetParametersResult {
        rcl_interfaces::msg::SetParametersResult result;
        result.successful = true;
        for (const auto & p : params) {
          if (p.get_name() == "greeting") {
            greeting_ = p.as_string();
          } else if (p.get_name() == "period_ms") {
            period_ms_ = p.as_int();
            timer_->cancel();
            timer_ = this->create_wall_timer(
              std::chrono::milliseconds(period_ms_),
              [this]() { RCLCPP_INFO(this->get_logger(), "%s", greeting_.c_str()); });
          }
        }
        return result;
      });
  }

private:
  std::string greeting_;
  int         period_ms_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::node_interfaces::OnSetParametersCallbackHandle::SharedPtr param_cb_handle_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<ParamDemo>());
  rclcpp::shutdown();
  return 0;
}
```

🧠 **Drei wichtige Punkte:**

1. **`declare_parameter`** muss aufgerufen werden, sonst wirft `get_parameter` eine Exception. Default-Wert + Typ legen den Parameter implizit fest.
2. **`ParameterDescriptor`** mit Range/Beschreibung ist optional, aber empfohlen — Tools wie `rqt_reconfigure` nutzen das für die GUI.
3. **`add_on_set_parameters_callback`** wird **vor** dem Setzen aufgerufen und kann via `result.successful = false` setzen ablehnen. Das ist der Hook für Validierung.

### 6.2 In CMakeLists einbinden

```cmake
add_executable(param_demo src/param_demo.cpp)
ament_target_dependencies(param_demo rclcpp)

install(TARGETS talker listener param_demo
        DESTINATION lib/${PROJECT_NAME})
```

### 6.3 Bauen und Spielen

```bash
cd ~/ros2_ws
colcon build --packages-select my_first_pkg --symlink-install
source install/setup.bash
```

🔧 Verschiedene Starts ausprobieren:

```bash
# Default
ros2 run my_first_pkg param_demo

# Parameter beim Start setzen (Single-Use)
ros2 run my_first_pkg param_demo --ros-args -p greeting:="Hallo Welt" -p period_ms:=250

# Aus YAML laden
cat > /tmp/params.yaml <<'EOF'
param_demo:
  ros__parameters:
    greeting: "Servus aus Regensburg"
    period_ms: 750
EOF
ros2 run my_first_pkg param_demo --ros-args --params-file /tmp/params.yaml
```

🔧 Parameter zur **Laufzeit** ändern (in zweitem Terminal):

```bash
ros2 param set /param_demo greeting "Neue Begrüßung"
ros2 param set /param_demo period_ms 200
ros2 param list /param_demo
ros2 param describe /param_demo period_ms
```

Du solltest sehen, dass die Log-Ausgabe sofort wechselt und die Frequenz sich ändert.

### 6.4 Übung

1. Lehne via Callback einen Wert `period_ms < 100` ab (`result.successful = false; result.reason = "..."`).
2. Versuche, von der CLI einen ungültigen Wert zu setzen. Was zeigt `ros2 param set`?

---

## Teil 7 — Fortgeschrittene Themen

### 7.1 Eigene Message- und Service-Typen

Pakete mit Interfaces sollten **immer** in einem eigenen Package liegen (Konvention: `<projekt>_msgs`).

🔧 Anlegen:

```bash
cd ~/ros2_ws/src
ros2 pkg create --build-type ament_cmake --license Apache-2.0 my_first_pkg_msgs
```

🔧 `~/ros2_ws/src/my_first_pkg_msgs/msg/Temperature.msg`:

```
# Temperature.msg
std_msgs/Header header
float32 celsius
float32 covariance   # variance of measurement
```

🔧 `~/ros2_ws/src/my_first_pkg_msgs/srv/SetTarget.srv`:

```
# SetTarget.srv — Request
float32 desired_celsius
---
# Response
bool success
string message
```

🔧 `package.xml` des `_msgs`-Pakets ergänzen:

```xml
<buildtool_depend>ament_cmake</buildtool_depend>
<depend>std_msgs</depend>
<buildtool_depend>rosidl_default_generators</buildtool_depend>
<exec_depend>rosidl_default_runtime</exec_depend>
<member_of_group>rosidl_interface_packages</member_of_group>
```

🔧 `CMakeLists.txt` des `_msgs`-Pakets:

```cmake
cmake_minimum_required(VERSION 3.8)
project(my_first_pkg_msgs)

find_package(ament_cmake REQUIRED)
find_package(std_msgs REQUIRED)
find_package(rosidl_default_generators REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/Temperature.msg"
  "srv/SetTarget.srv"
  DEPENDENCIES std_msgs
)

ament_export_dependencies(rosidl_default_runtime)
ament_package()
```

🔧 Bauen:

```bash
cd ~/ros2_ws
colcon build --packages-select my_first_pkg_msgs
source install/setup.bash
ros2 interface show my_first_pkg_msgs/msg/Temperature
ros2 interface show my_first_pkg_msgs/srv/SetTarget
```

Um in einer anderen Node die neuen Typen zu nutzen: `find_package(my_first_pkg_msgs REQUIRED)` in deren `CMakeLists.txt`, `ament_target_dependencies(... my_first_pkg_msgs)`, `<depend>my_first_pkg_msgs</depend>` in `package.xml`, und im C++-Code `#include "my_first_pkg_msgs/msg/temperature.hpp"`.

### 7.2 Launch Files

Bisher haben wir jeden Node einzeln gestartet. **Launch Files** orchestrieren mehrere Nodes mit Parametern.

🔧 Ordner anlegen:

```bash
mkdir -p ~/ros2_ws/src/my_first_pkg/launch
```

🔧 `~/ros2_ws/src/my_first_pkg/launch/demo.launch.py`:

```python
from launch import LaunchDescription
from launch_ros.actions import Node

def generate_launch_description():
    return LaunchDescription([
        Node(
            package='my_first_pkg',
            executable='talker',
            name='my_talker',
            output='screen',
        ),
        Node(
            package='my_first_pkg',
            executable='listener',
            name='my_listener',
            output='screen',
        ),
        Node(
            package='my_first_pkg',
            executable='param_demo',
            name='param_demo',
            output='screen',
            parameters=[{
                'greeting': 'Started via launch file',
                'period_ms': 500,
            }],
        ),
    ])
```

🔧 In `CMakeLists.txt` installieren:

```cmake
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})
```

🔧 Bauen und starten:

```bash
cd ~/ros2_ws
colcon build --packages-select my_first_pkg
source install/setup.bash
ros2 launch my_first_pkg demo.launch.py
```

Drei Nodes laufen in einem Terminal. `Ctrl+C` beendet alle gemeinsam.

### 7.3 QoS — Quality of Service

QoS ist eines der mächtigsten (und am meisten unterschätzten) Features. Hier nur das Wesentliche; in deiner Welt entspricht das ungefähr SOME/IP-Konfiguration mit Endpoint Options.

| Policy | Werte | Sinn |
|---|---|---|
| **Reliability** | `RELIABLE` / `BEST_EFFORT` | TCP-artig vs. UDP-artig |
| **Durability** | `VOLATILE` / `TRANSIENT_LOCAL` | Nur Live-Daten vs. "letzter Wert für späte Subscriber" |
| **History** | `KEEP_LAST(n)` / `KEEP_ALL` | Bufferverhalten |
| **Deadline** | Zeitspanne | Maximaler erwarteter Abstand zwischen Messages |
| **Liveliness** | `AUTOMATIC` / `MANUAL_BY_TOPIC` | Wie wird "alive" gemeldet |

Beispiel — Subscriber für Sensor (best effort, hochfrequent):

```cpp
auto qos = rclcpp::SensorDataQoS();   // Vordefiniertes Profil
subscription_ = this->create_subscription<sensor_msgs::msg::Imu>(
  "imu/data", qos, callback);
```

Beispiel — Latched/Sticky Topic für Konfig:

```cpp
auto qos = rclcpp::QoS(1).transient_local().reliable();
publisher_ = this->create_publisher<std_msgs::msg::String>("robot_description", qos);
```

⚠️ **Kompatibilität:** Wenn ein Publisher `BEST_EFFORT` ist und ein Subscriber `RELIABLE` verlangt, gibt es **keine Verbindung** (und keine Warnung außer im DDS-Log). Debugging-Hilfe:

```bash
ros2 topic info /chatter --verbose
```

zeigt die QoS-Profile beider Seiten.

### 7.4 Multi-Host und Discovery Server

Bei mehreren Rechnern (oder WSL-Hosts) kannst du **`ROS_DOMAIN_ID`** verwenden, um Netze logisch zu trennen (Default = 0):

```bash
export ROS_DOMAIN_ID=42
```

Alle Nodes mit gleicher ID sehen sich, andere ignorieren sie.

Für skalierbare Setups: **Fast DDS Discovery Server** statt Multicast:

```bash
# Auf Server-Host
fastdds discovery -i 0 -l 0.0.0.0 -p 11811

# Auf jedem Client-Host
export ROS_DISCOVERY_SERVER="<server-ip>:11811"
```

### 7.5 Lifecycle Nodes

Für Produktionscode in deiner SDV/Embedded-Welt sehr relevant: **`rclcpp_lifecycle::LifecycleNode`** statt `rclcpp::Node`. Bekommt einen expliziten State Machine (`unconfigured → inactive → active → finalized`) mit Transitions (`configure`, `activate`, `deactivate`, `cleanup`, `shutdown`).

Sinnvoll wenn:

- Initialisierung schwergewichtig ist (Sensor-Kalibrierung, Netzverbindung).
- Du Nodes deterministisch starten/stoppen willst (z.B. Failover).
- Übergeordnetes Health-Management nötig ist.

Die offizielle Doku hat ein vollständiges Beispiel: [Lifecycle](https://design.ros2.org/articles/node_lifecycle.html). Für den Einstieg reicht eine normale `Node` aber völlig.

### 7.6 Composable Nodes

Mehrere Nodes in **einem Prozess** als Shared Libraries laden statt jeweils eigene Executables → Zero-Copy Intra-Process Communication. Sehr relevant für High-Bandwidth-Datenflüsse (Kamera → Vision → Tracking) — kann den Faktor 10x Latenz/Throughput bringen. Stichwort: `rclcpp_components::ComponentManager`.

---

## Teil 8 — Debugging & Tooling

### 8.1 rqt — der Schweizer-Taschenmesser-GUI

```bash
rqt
```

Plugin-System; die wichtigsten Plugins:

- **rqt_graph**: Topic-Graph live.
- **rqt_console**: alle ROS-Logs farbig, filterbar.
- **rqt_plot**: Live-Plot von numerischen Topic-Feldern.
- **rqt_reconfigure**: Parameter aller Nodes per Slider/Textfeld.
- **rqt_service_caller**: Services per GUI aufrufen.
- **rqt_bag**: Bag-Inhalte visualisieren.

### 8.2 Bag-Dateien — Aufzeichnen & Replay

```bash
# Alle Topics aufzeichnen
ros2 bag record -a -o my_session

# Nur bestimmte Topics
ros2 bag record /chatter /turtle1/pose -o turtle_session

# Info über Bag
ros2 bag info my_session

# Replay
ros2 bag play my_session

# Mit veränderter Geschwindigkeit
ros2 bag play my_session --rate 0.5
```

Format ist seit Jazzy standardmäßig **MCAP** (statt SQLite3) — kompakt und schnell.

### 8.3 Doctor und Diagnose

```bash
ros2 doctor             # Konsistenzprüfung
ros2 doctor --report    # Verbose Bericht
ros2 wtf                # gleiche Funktion, alternativer Name
```

### 8.4 Logging-Level zur Laufzeit ändern

```bash
ros2 service call /listener/set_logger_levels rcl_interfaces/srv/SetLoggerLevels \
  "{levels: [{name: 'listener', level: 10}]}"
```

(`10 = DEBUG`, `20 = INFO`, `30 = WARN`, `40 = ERROR`, `50 = FATAL`.)

### 8.5 Typische Probleme und ihre Symptome

| Symptom | Wahrscheinliche Ursache | Quick-Fix |
|---|---|---|
| `ros2 run X Y` findet Executable nicht | `install(TARGETS ...)` vergessen oder `source install/setup.bash` vergessen | Beides prüfen |
| Subscriber bekommt keine Nachrichten | QoS-Mismatch, falscher Topic-Name, kein `spin` | `ros2 topic info -v`, `ros2 node info` |
| `colcon build` schlägt nach Refactoring kommisch fehl | Stale Build-Cache | `rm -rf build install log && colcon build` |
| Lange Build-Zeiten | Volle Workspace-Rebuilds | `--packages-select <pkg>` oder `--packages-up-to <pkg>` |
| Nodes sehen sich nicht über WSL hinweg | DDS Multicast / Domain ID | Discovery Server oder gleiche `ROS_DOMAIN_ID` |
| `rclcpp` Exceptions zur Laufzeit | Parameter vor `declare_parameter` abgefragt | Declare immer im Constructor |

---

## Cheat-Sheet (zum Ausdrucken)

```text
# WORKSPACE-WORKFLOW
cd ~/ros2_ws
colcon build --symlink-install                    # alles bauen
colcon build --packages-select pkgA pkgB          # gezielt
colcon build --packages-up-to my_node             # Node + alle Deps
source install/setup.bash                         # in jedem neuen Shell

# RUN
ros2 run <pkg> <executable>
ros2 launch <pkg> <file.launch.py>

# NODES
ros2 node list
ros2 node info /node_name

# TOPICS
ros2 topic list [-t]
ros2 topic info /topic [-v]
ros2 topic echo /topic
ros2 topic hz /topic
ros2 topic pub /topic <type> "<yaml>"
ros2 interface show <type>

# SERVICES
ros2 service list [-t]
ros2 service type /srv
ros2 service call /srv <type> "<yaml>"

# PARAMETER
ros2 param list [/node]
ros2 param get /node param_name
ros2 param set /node param_name value
ros2 param describe /node param_name
ros2 param dump /node > params.yaml
ros2 run <pkg> <exe> --ros-args --params-file params.yaml
ros2 run <pkg> <exe> --ros-args -p name:=value

# BAGS
ros2 bag record -a -o session_name
ros2 bag play  session_name [--rate 0.5] [--loop]
ros2 bag info  session_name

# DIAGNOSE
ros2 doctor
rqt
rqt_graph
```

---

## Weiterführende Quellen

Beim Schreiben dieses Guides bewusst nur grundlegende Konzepte abgedeckt. Für tiefer:

- **Offizielle Tutorials** — die kanonische Referenz, ich habe die Struktur bewusst an diese angelehnt: <https://docs.ros.org/en/jazzy/Tutorials.html>
- **Design Documents** — wenn dich das *Warum* hinter ROS-2-Entscheidungen interessiert (sehr lesenswert für jemanden mit AUTOSAR-Hintergrund): <https://design.ros2.org/>
- **rclcpp API** — Class Reference: <https://docs.ros.org/en/jazzy/p/rclcpp/>
- **automaticaddison.com** — viele kommentierte C++-Beispiele auf Jazzy (gute Ergänzung, wenn du anwendungsnähere Beispiele suchst).
- **MOGI-ROS auf GitHub** — strukturierter Hochschulkurs mit Übungen.
- **ROS Discourse** — Community-Diskussion, sehr aktiv: <https://discourse.ros.org/>
- **Robotics Stack Exchange** — Q&A mit Tag `ros2`.

## Was du als Nächstes lernen solltest

Wenn der Stoff bis hier sitzt:

1. **Actions** — Lifecycle wie Services, aber asynchron mit Feedback und Cancel. Konzeptuell wichtig.
2. **TF2** — Transformationsbaum für Koordinatensysteme. Für jede Robotik unverzichtbar.
3. **Lifecycle Nodes** — bei Production-Code in deiner SDV-Welt nahezu Pflicht.
4. **Composition / Intra-Process Communication** — bei Sensor-Pipelines der Performance-Hebel.
5. **ros2_control** — wenn du echte Hardware-Aktuatoren ansteuern willst.
6. **Nav2** — komplettes Navigations-Framework, gutes Beispiel für eine ausgewachsene ROS-2-Anwendung.
