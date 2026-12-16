#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <NTPClient.h>
#include <Arduino.h>
#include <PCF8574.h>

// Wi-Fi credentials
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 7200, 60000); // UTC+2 (Adjust based on your timezone)

bool goodMorningTriggeredToday = false; // Prevent multiple triggers in a single day

ESP8266WebServer server(80);

// Set i2c address
PCF8574 dev1(0x27); //this is according to address found on i2c_scanner
PCF8574 dev2(0x26); //this is according to address found on i2c_scanner

// States for triggers, actions, rooms and schedules //
bool triggerStates[6] = {false, false, false, false, false, false}; 
bool roomStates[4] = {false, false, false, false};                  
bool actionStates[19] = {false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false};
bool scheduleStates[2] = {false, false}; 

// LED pins ESP8266
#define ENA_PIN 15  // D8 - GPIO15
#define LM35_PIN A0 // Connect LM35 to A0 (Analog pin)

// LED pins dev1 (0x27)
#define LED_PIN_SHUTTERS_UP P0         // D2 - GPIO4
#define LED_PIN_SHUTTERS_DOWN P1      // D5 - GPIO14
#define LED_PIN_AWAY_MODE P2     // D0 - GPIO16
#define LED_PIN_WATER_HEATER P3      // D1 - GPIO5
#define LED_PIN_HEATING P4    // D3 - GPIO0
#define LED_PIN_COOLING P5   // D6 - GPIO12
#define LED_PIN_AUTOMATIC_THERMOSTAT P6  // 
#define LED_PIN_LIVING_ROOM P7      // D7 - GPIO13 // Removed for now

// LED pins dev2 (0x26)
#define LED_PIN_BATHROOM P0  // 
#define LED_PIN_BEDROOM P1  // 
#define PHOT_UP_PIN P2    // D4 - GPIO2 (Φωτοδίοδος πάνω)
#define PHOT_DOWN_PIN P3 // D7 - GPIO13 (Φωτοδίοδος κάτω)
#define LED_PIN_SHUTTERS_STOP P4       // D4 - GPIO2

// Variables for temperature and control states
float temperature = 0.0;
unsigned long lastTempCheck = 0; // To track time for periodic checks
const unsigned long tempCheckInterval = 2000; // Check every 2 seconds

unsigned long waterHeaterStartTime = 0; // Track when Water Heater turns on
bool waterHeaterTimerActive = false;   // Track if timer is active

// Serve the main page
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Smart Home Control</title>
    <style>
       body {
            font-family: 'Noto Sans', sans-serif;
            margin: 0;
            padding: 0;
            background-color: #FFFFFF;
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: start;
            min-height: 100vh;
        }

        .title-rectangle {
            width: 929px;
            height: 61px;
            background-color: #EFEFEF;
            border-radius: 16px;
            display: flex;
            align-items: center;
            justify-content: space-between; 
            padding: 0 20px; 
            margin-top: 50px;
        }

        .title-text {
            color: #393838;
            font-size: 28px;
            font-weight: bold;
        }

        #temperature-clock-container {
          display: flex;
          align-items: center;  /* Aligns time & temperature perfectly */
          gap: 20px; /* Adjust spacing between temperature & time */
          justify-content: flex-end; /* Keep both on the right */
        }

        .info-display {
            font-family: 'Noto Sans', sans-serif;
            font-size: 18px; 
            font-weight: 900; 
            color: #393838;
        }

        .main-rectangle {
    width: 929px;
    min-height: 600px;  /* Allow it to grow */
    height: auto;        /* Adjust height dynamically */
    max-height: none;    /* Ensure it never limits itself */
    background-color: #EFEFEF;
    border-radius: 16px;
    display: flex;
    flex-direction: column;
    align-items: center;
    padding: 30px;
    margin-top: 30px;
    box-shadow: 0 4px 10px rgba(0, 0, 0, 0.1);
    overflow: visible;  /* Prevents unwanted scrollbars */
}

        .buttons-container {
            display: flex;
            gap: 30px;
            margin-bottom: 30px;
        }
        
        .button {
            background-color: #FFFFFF;
            color: #464646;
            font-size: 18px;
            font-weight: bold;
            text-decoration: none;
            border: none;
            cursor: pointer;
            padding: 10px 20px;
            border-radius: 16px;
            box-shadow: 0 2px 6px rgba(0, 0, 0, 0.1);
            transition: transform 0.2s;
        }

        .button:hover {
            transform: scale(1.05);
        }

        .triggers-container, .rooms-container, .actions-container {
            display: grid;
            grid-template-columns: repeat(3, 1fr);
            gap: 30px;
            margin-top: 20px;
        }

        .trigger-rectangle, .room-rectangle, .action-rectangle, .schedule-rectangle {
    width: 230px;
    height: 177px;
    background-color: #FFFFFF;
    border-radius: 16px;
    box-shadow: 0 4px 6px rgba(0, 0, 0, 0.1); /* Always visible shadow */
    display: flex;
    align-items: center;
    justify-content: center;
    font-size: 18px;
    font-weight: bold;
    color: #464646;
    transition: all .3s ease-in; /* Smooth transition */
    cursor: pointer;
}
.trigger-rectangle:hover, .room-rectangle:hover, .action-rectangle:hover, .schedule-rectangle:hover {
    transform: scale(1.05);
    box-shadow: 0 6px 10px rgba(0, 0, 0, 0.2); /* Optional hover effect */
}

        .trigger-rectangle:hover, .room-rectangle:hover, .action-rectangle:hover {
            transform: scale(1.05);
            box-shadow: 0 6px 10px rgba(0, 0, 0, 0.2);
        }
        html, body {
            overflow-y: scroll;
        }

        .schedules-container {
    display: grid;
    grid-template-columns: repeat(3, 1fr); /* Matches Scenarios and Rooms */
    gap: 30px;
    margin-top: 20px;
        }

      .action-rectangle {
          width: 230px;
          height: 177px;
          background-color: #FFFFFF;
          border-radius: 16px;
          box-shadow: 0 4px 6px rgba(0, 0, 0, 0.1);
          box-shadow: 0 4px 6px rgba(0, 0, 0, 0.1) !important;
          display: flex !important;
          align-items: center;
          justify-content: center;
          font-size: 18px;
          font-weight: bold;
          color: #464646;
         transition: all .3s ease-in !important;
          cursor: pointer;
      }
    

      .action-rectangle:hover {
         transform: scale(1.05);
           box-shadow: 0 6px 10px rgba(0, 0, 0, 0.2);
      }
        .schedule-rectangle {
         width: 230px;
        height: 177px;
        background-color: #FFFFFF;
        border-radius: 16px;
        box-shadow: 0 4px 6px rgba(0, 0, 0, 0.1) !important;
        display: flex !important;
        align-items: center;
        justify-content: center;
        font-size: 18px;
        font-weight: bold;
        color: #464646;
        transition: all .3s ease-in !important;
        cursor: pointer;
      }

      .schedule-rectangle:hover {
        transform: scale(1.05);
        box-shadow: 0 6px 10px rgba(0, 0, 0, 0.2);
      }
    </style>



</head>
<body>
    <div class="title-rectangle">
        
    <span class="title-text">Hello, Maria</span>

    <div id="temperature-clock-container">
        <span id="temperature-display" class="info-display">-- °C</span>
        <span id="clock-display" class="info-display">--:--</span>
    </div>
    </div>

    <div class="main-rectangle">
        <div class="buttons-container">
            <button class="button" onclick="showScenarios()">Scenarios</button>
            <button class="button" onclick="showActions()">Actions</button>
            <button class="button" onclick="showRooms()">Rooms</button>
            <button class="button" onclick="showSchedules()">Scheduled</button>
            </div>

        
        <div class="triggers-container" id="triggers-container">
       <div class="trigger-rectangle" id="trigger-1" onclick="toggleTrigger(1)">Good Morning</div>
       <div class="trigger-rectangle" id="trigger-2" onclick="toggleTrigger(2)">Good Night</div>
       <div class="trigger-rectangle" id="trigger-3" onclick="toggleTrigger(3)">Away Mode</div>
       <div class="trigger-rectangle" id="trigger-4" onclick="toggleTrigger(4)">Shutters UP</div>
       <div class="trigger-rectangle" id="trigger-5" onclick="toggleTrigger(5)">Shutters DOWN</div>
       <div class="trigger-rectangle" id="trigger-6" onclick="toggleTrigger(6)">All Lights OFF</div>
       </div>

        <div class="rooms-container" id="rooms-container" style="display: none;">
            <div class="room-rectangle" id="room-1" onclick="toggleRoom(1)">Bedroom</div>
            <div class="room-rectangle" id="room-2" onclick="toggleRoom(2)">Living Room & Kitchen</div>
       
            <div class="room-rectangle" id="room-4" onclick="toggleRoom(4)">Bathroom</div>
        </div>

        <div class="actions-container" id="actions-container" style="display: none;">
            <div class="action-rectangle" id="action-1" onclick="toggleAction(1)">Water Heater</div>
            <div class="action-rectangle" id="action-2" onclick="toggleAction(2)">Shutters UP</div>
            <div class="action-rectangle" id="action-3" onclick="toggleAction(3)">Shutters STOP</div>
            <div class="action-rectangle" id="action-4" onclick="toggleAction(4)">Shutters DOWN</div>
            <div class="action-rectangle" id="action-5" onclick="toggleAction(5)">Heating</div>
            <div class="action-rectangle" id="action-6" onclick="toggleAction(6)">Cooling</div>
            <div class="action-rectangle" id="action-7" onclick="toggleAction(7)">Automatic Thermostat</div>
            <div class="action-rectangle" id="action-8" onclick="toggleWindowMotor()">Shutter ON/OFF</div>
        </div>

        <div class="schedules-container" id="schedules-container" style="display: none;">
    <div class="schedule-rectangle" id="schedule-1" onclick="toggleSchedule(1)">Good Morning</div>
    <div class="schedule-rectangle" id="schedule-2" onclick="toggleSchedule(2)">Good Night</div>
</div>

    </div>
</div>
  

     <script>


  let triggerStates = [false, false, false, false, false, false];
  let roomStates = [false, false, false, false];
  let actionStates = new Array(19).fill(false); // Corrected to match 19 actions
  let scheduleStates = [false, false]; // [Good Morning, Good Night]


  function toggleSchedule(index) {
    // Toggle the state
    scheduleStates[index - 1] = !scheduleStates[index - 1];

    // Update UI immediately
    document.getElementById("schedule-" + index).style.backgroundColor = scheduleStates[index - 1] ? "#4EC7B2" : "#FFFFFF";

    // Save to localStorage for persistence
    localStorage.setItem("scheduleStates", JSON.stringify(scheduleStates));

    // Send request to update server state
    fetch(`/schedule?index=${index}&state=${scheduleStates[index - 1]}`)
        .then(response => response.json())
        .then(data => {
            // Ensure the UI matches the updated server state
            scheduleStates[data.index - 1] = data.state;
            document.getElementById("schedule-" + data.index).style.backgroundColor = data.state ? "#4EC7B2" : "#FFFFFF";
        })
        .catch(error => console.error("Error updating schedule state:", error));
}

// Load schedule states on page load
function loadScheduleStates() {
    if (localStorage.getItem("scheduleStates")) {
        scheduleStates = JSON.parse(localStorage.getItem("scheduleStates"));
        scheduleStates.forEach((state, index) => {
            document.getElementById("schedule-" + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
        });
    }
}

  function fetchScheduleStates() {
    fetch('/getScheduleStates')
        .then(response => response.json())
        .then(data => {
            data.forEach((state, index) => {
                scheduleStates[index] = state;
                document.getElementById("schedule-" + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
            });
        })
        .catch(error => console.error("Error fetching schedule states:", error));
}
function fetchScenariosLEDStates() {
    fetch('/getLEDStates')
        .then(response => response.json())
        .then(data => {
            let shuttersUpState = data[1];  // Shutters UP
            let shuttersDownState = data[3]; // Shutters DOWN

            //Ενημέρωση των κουμπιών στο Scenarios
            document.getElementById("trigger-4").style.backgroundColor = shuttersUpState ? "#4EC7B2" : "#FFFFFF";
            document.getElementById("trigger-5").style.backgroundColor = shuttersDownState ? "#4EC7B2" : "#FFFFFF";
        })
        .catch(error => console.error("Error fetching Scenarios LED states:", error));
}

setInterval(fetchScenariosLEDStates, 500);


// Load states from localStorage
    function loadStates() {get
    // Load trigger states
    if (localStorage.getItem('triggerStates')) {
        triggerStates = JSON.parse(localStorage.getItem('triggerStates'));
        triggerStates.forEach((state, index) => {
            document.getElementById('trigger-' + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
        });
    }

    // Load room states
    if (localStorage.getItem('roomStates')) {
        roomStates = JSON.parse(localStorage.getItem('roomStates'));
        roomStates.forEach((state, index) => {
            document.getElementById('room-' + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
        });
    }

    // Load action states
    if (localStorage.getItem('actionStates')) {
        actionStates = JSON.parse(localStorage.getItem('actionStates'));
        actionStates.forEach((state, index) => {
            document.getElementById('action-' + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
        });
      }
    }

// Save states to localStorage
  function saveStates() {
    localStorage.setItem('triggerStates', JSON.stringify(triggerStates));
    localStorage.setItem('roomStates', JSON.stringify(roomStates));
    localStorage.setItem('actionStates', JSON.stringify(actionStates));
  }

// Toggle functions
function toggleTrigger(index) {
    let newState = !triggerStates[index - 1];
    triggerStates[index - 1] = newState;
    document.getElementById('trigger-' + index).style.backgroundColor = newState ? "#4EC7B2" : "#FFFFFF";

    fetch(`/trigger?index=${index}&state=${newState}`)
        .then(response => response.json())
        .then(data => {
            triggerStates[data.index - 1] = data.state;
            document.getElementById('trigger-' + data.index).style.backgroundColor = data.state ? "#4EC7B2" : "#FFFFFF";

            // If "All Lights OFF" is triggered, update all room UI buttons
            if (data.index === 6 && data.state) {
                document.getElementById('room-1').style.backgroundColor = "#FFFFFF"; // Bedroom
                document.getElementById('room-4').style.backgroundColor = "#FFFFFF"; // Bathroom
                document.getElementById('room-2').style.backgroundColor = "#FFFFFF"; // Living Room
            }
        })
        .catch(error => console.error("Error updating trigger state:", error));
}


function toggleRoom(index) {
    roomStates[index - 1] = !roomStates[index - 1];
    document.getElementById('room-' + index).style.backgroundColor = roomStates[index - 1] ? "#4EC7B2" : "#FFFFFF";
    saveStates();
    fetch(`/room?index=${index}&state=${roomStates[index - 1]}`);
}

function toggleAction(index) {
    let newState = !actionStates[index - 1];

    // Ensure Shutters UP & DOWN cannot be ON at the same time
    if (index === 2 && newState) { // Shutters UP activated
        actionStates[3] = false; // Turn OFF Shutters DOWN
        document.getElementById("action-4").style.backgroundColor = "#FFFFFF";
    } 
    if (index === 4 && newState) { // Shutters DOWN activated
        actionStates[1] = false; // Turn OFF Shutters UP
        document.getElementById("action-2").style.backgroundColor = "#FFFFFF";
    }

    // If Shutters STOP is pressed, turn OFF both UP & DOWN
    if (index === 3 && newState) { 
        actionStates[1] = false; // Turn OFF Shutters UP
        actionStates[3] = false; // Turn OFF Shutters DOWN
        document.getElementById("action-2").style.backgroundColor = "#FFFFFF";
        document.getElementById("action-4").style.backgroundColor = "#FFFFFF";
        document.getElementById("action-8").style.backgroundColor = "#FFFFFF"; // Also turn off Window Shutter button
    }

    // Water Heater (Index 1) - Ensure it updates in UI automatically
    if (index === 1) {
        if (newState) {
            console.log("Water Heater ON - Auto turn-off will be triggered in ESP");
        } else {
            console.log(" Water Heater OFF - UI should reflect this immediately");
        }
    }

    //  Automatic Thermostat Logic
    if (index === 7) { // If Auto Thermostat is turned ON
        if (newState) {
            actionStates[5] = false; // Turn OFF Heating
            actionStates[6] = false; // Turn OFF Cooling
            document.getElementById('action-5').style.backgroundColor = "#FFFFFF";
            document.getElementById('action-6').style.backgroundColor = "#FFFFFF";
        }
    }
    if (index === 5 || index === 6) { // If Heating or Cooling is turned ON
        if (newState) {
            actionStates[7] = false; // Turn OFF Auto Thermostat
            document.getElementById('action-7').style.backgroundColor = "#FFFFFF";
        }
    }

    // Update UI instantly (optimistic update)
    document.getElementById("action-" + index).style.backgroundColor = newState ? "#4EC7B2" : "#FFFFFF";
    actionStates[index - 1] = newState;

    // Send request and ensure the UI updates from the ESP immediately
    fetch(`/action?index=${index}&state=${newState}`)
        .then(response => {
            if (!response.ok) throw new Error("Network response was not ok");
            return response.json();
        })
        .then(data => {
            //  UI is always in sync with ESP response
            actionStates[data.index - 1] = data.state;
            document.getElementById("action-" + data.index).style.backgroundColor = data.state ? "#4EC7B2" : "#FFFFFF";

            // Fetch the latest LED states IMMEDIATELY after the action
            return fetchLEDStates();
        })
        .catch(error => {
            console.error(" Error updating action state:", error);
            //  Revert UI if request fails
            actionStates[index - 1] = !newState;
            document.getElementById("action-" + index).style.backgroundColor = !newState ? "#4EC7B2" : "#FFFFFF";
        });
}


function fetchMotorState() {
    fetch('/getMotorState')
        .then(response => response.json())
        .then(data => {
            document.getElementById("action-2").style.backgroundColor = data.shuttersUp ? "#4EC7B2" : "#FFFFFF";
            document.getElementById("action-4").style.backgroundColor = data.shuttersDown ? "#4EC7B2" : "#FFFFFF";
        })
        .catch(error => console.error("❌ Error fetching motor state:", error));
}

setInterval(fetchMotorState, 500);


// Fetch states from server
function fetchStates() {
    fetch('/getTriggerStates')
        .then(response => response.json())
        .then(data => {
            data.forEach((state, index) => {
                triggerStates[index] = state;
                document.getElementById('trigger-' + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
            });
        });

    fetch('/getRoomStates')
        .then(response => response.json())
        .then(data => {
            data.forEach((state, index) => {
                roomStates[index] = state;
                document.getElementById('room-' + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
            });
        });

    fetch('/getActionStates')
        .then(response => response.json())
        .then(data => {
            data.forEach((state, index) => {
                actionStates[index] = state;
                document.getElementById('action-' + (index + 1)).style.backgroundColor = state ? "#4EC7B2" : "#FFFFFF";
            });
        });
}

function fetchTemperature() {
    fetch('/getTemperature')
        .then(response => response.json())
        .then(data => {
            document.getElementById('temperature-display').innerText = data.temperature + " °C";
        })
        .catch(error => console.error("Error fetching temperature:", error));
}

function updateClock() {
    let now = new Date();
    let hours = now.getHours().toString().padStart(2, '0');
    let minutes = now.getMinutes().toString().padStart(2, '0');
    document.getElementById('clock-display').innerText = `${hours}:${minutes}`;
}


// Update clock every second
setInterval(updateClock, 1000);

// Run immediately on page load
updateClock(); 

// Fetch temperature every 2 seconds
setInterval(fetchTemperature, 2000);


function fetchLEDStates() {
    fetch('/getLEDStates')
        .then(response => response.json())
        .then(data => {
            let bedroomState = data[6];  
            let bathroomState = data[7];  
            let livingRoomState = data[8];

            // Only update UI if the state actually changed (prevents flickering)
            if (document.getElementById('room-1').style.backgroundColor !== (bedroomState ? "#4EC7B2" : "#FFFFFF")) {
                document.getElementById('room-1').style.backgroundColor = bedroomState ? "#4EC7B2" : "#FFFFFF";
            }
            if (document.getElementById('room-4').style.backgroundColor !== (bathroomState ? "#4EC7B2" : "#FFFFFF")) {
                document.getElementById('room-4').style.backgroundColor = bathroomState ? "#4EC7B2" : "#FFFFFF";
            }
            if (document.getElementById('room-2').style.backgroundColor !== (livingRoomState ? "#4EC7B2" : "#FFFFFF")) {
                document.getElementById('room-2').style.backgroundColor = livingRoomState ? "#4EC7B2" : "#FFFFFF";
            }
        })
        .catch(error => console.error("❌ Error fetching LED states:", error));
}



// Calling this function every 500ms for "live" update
setInterval(fetchLEDStates, 500);


function saveScheduleStates() {
    localStorage.setItem('scheduleStates', JSON.stringify(scheduleStates));
}

function toggleSchedule(index) {
    scheduleStates[index - 1] = !scheduleStates[index - 1];
    document.getElementById("schedule-" + index).style.backgroundColor = scheduleStates[index - 1] ? "#4EC7B2" : "#FFFFFF";
    
    // Save to localStorage
    saveScheduleStates();

    // Send request to update server state
    fetch(`/schedule?index=${index}&state=${scheduleStates[index - 1]}`);
}


// Page Navigation
function showScenarios() {
    document.getElementById("triggers-container").style.display = "grid";
    document.getElementById("rooms-container").style.display = "none";
    document.getElementById("actions-container").style.display = "none";
    document.getElementById("schedules-container").style.display = "none"; 
    window.scrollTo(0, 0);
}

function showRooms() {
    document.getElementById("triggers-container").style.display = "none";
    document.getElementById("rooms-container").style.display = "grid";
    document.getElementById("actions-container").style.display = "none";
    document.getElementById("schedules-container").style.display = "none"; 
    window.scrollTo(0, 0);
}

function showActions() {
     document.getElementById("triggers-container").style.display = "none";
    document.getElementById("rooms-container").style.display = "none";
    document.getElementById("schedules-container").style.display = "none";
    document.getElementById("actions-container").style.display = "grid"; 

    // Force grid reflow
    document.getElementById("actions-container").offsetHeight; 
    window.scrollTo(0, 0);
}

function showSchedules() {
      document.getElementById("triggers-container").style.display = "none";
    document.getElementById("rooms-container").style.display = "none";
    document.getElementById("actions-container").style.display = "none";
    document.getElementById("schedules-container").style.display = "grid";

    // Force a small reflow to ensure CSS transitions apply
    document.getElementById("schedules-container").offsetHeight;
window.scrollTo(0, 0);
}

let windowMotorState = false;

  function toggleWindowMotor() {
      windowMotorState = !windowMotorState; // Change of State
      fetch(`/windowMotor?state=${windowMotorState}`)
          .then(response => response.text())
          .then(data => {
              console.log("Motor:", data);
              document.getElementById("action-8").style.backgroundColor = windowMotorState ? "#4EC7B2" : "#FFFFFF";
          })
          .catch(error => console.error("Error:", error));
  }


// Initialize states on page load
window.onload = loadStates;  

fetchLEDStates(); 
loadScheduleStates();
fetchScheduleStates(); // Fetch initial LED states


// Periodically fetch states
setInterval(fetchStates, 500);

</script>
</body>
</html>
  )rawliteral";

 void handleRoot() {
    server.send_P(200, "text/html", index_html);  // `send_P()` to serve from Flash memory!!!!!
}

 
float readTemperature() { // Function to read Temperature from LM35
  int samples = 10;  // Take multiple samples to avoid noise
  float total = 0.0;
  
  for (int i = 0; i < samples; i++) {
    total += analogRead(LM35_PIN);
    delay(10);  // Small delay between samples
  }
  
  float avgReading = total / samples;
  float voltage = (avgReading * 3.3) / 1024.0;  // Convert to voltage
  float temp = voltage / 0.01;  // LM35 outputs 10mV/°C

  return temp;
}

void handleTemperatureControl() {
    // Read temperature from LM35
    temperature = readTemperature(); // Calling the function of readTemperature();

    // Automatic Thermostat is ON: Control Heating & Cooling Automatically
    if (actionStates[7]) {  
        // Ensure manual Heating & Cooling are OFF
        actionStates[5] = false;
        actionStates[6] = false;
        dev1.digitalWrite(LED_PIN_HEATING, LOW);
        dev1.digitalWrite(LED_PIN_COOLING, LOW);

        // Apply automatic control based on temperature
        if (temperature < 19.0) {
            // Turn ON Heating, Turn OFF Cooling
            dev1.digitalWrite(LED_PIN_HEATING, HIGH);
            dev1.digitalWrite(LED_PIN_COOLING, LOW);
            actionStates[5] = true;  // Heating ON
            actionStates[6] = false; // Cooling OFF
        } else if (temperature > 23.0) {
            // Turn ON Cooling, Turn OFF Heating
            dev1.digitalWrite(LED_PIN_HEATING, LOW);
            dev1.digitalWrite(LED_PIN_COOLING, HIGH);
            actionStates[5] = false; // Heating OFF
            actionStates[6] = true;  // Cooling ON
        } else {
            // If temperature is within range (19-23°C), turn both OFF
            dev1.digitalWrite(LED_PIN_HEATING, LOW);
            dev1.digitalWrite(LED_PIN_COOLING, LOW);
            actionStates[5] = false;
            actionStates[6] = false;
        }
    } 
    // Automatic Thermostat is OFF: Allow Manual Control
    else {  
        // Manuall control of Heating & Cooling
        dev1.digitalWrite(LED_PIN_HEATING, actionStates[5] ? HIGH : LOW);
        dev1.digitalWrite(LED_PIN_COOLING, actionStates[6] ? HIGH : LOW);
    }

    // Temperature for Debugging
    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" °C");
    String json = "{\"index\":1,\"state\":false}";
}


void sendMotorStateToUI() { //Updates the UI
    String json = "{";
    json += "\"shuttersUp\":" + String(actionStates[1] ? "true" : "false") + ",";
    json += "\"shuttersDown\":" + String(actionStates[3] ? "true" : "false");
    json += "}";

    server.send(200, "application/json", json);
}

//Water heater logic to update the state on the server and the UI
void handleWaterHeaterControl() {
    if (waterHeaterTimerActive && millis() - waterHeaterStartTime >= 15 * 1000) { // Auto turn-off after 15s (change to 20min for real use)
        dev1.digitalWrite(LED_PIN_WATER_HEATER, LOW);  // Turn OFF the Water Heater
        waterHeaterTimerActive = false;  // Stop the timer!
        actionStates[0] = false;  // Update the internal state

        Serial.println("🔥 Water Heater turned OFF automatically.");

        // Send updated state to the UI
        String json = "{\"index\":1,\"state\":false}";
        server.send(200, "application/json", json);
    }
}


void checkGoodMorningSchedule() { // auto mallon einai ligo axristo
    timeClient.update();
    int currentHour = timeClient.getHours();
    int currentMinute = timeClient.getMinutes();

    // Check if it is 07:00 AM and the Good Morning schedule is enabled
    if (scheduleStates[0] && currentHour == 7 && currentMinute == 0 && !goodMorningTriggeredToday) {
        Serial.println("Executing Good Morning Schedule: Turning ON Water Heater & Auto Thermostat");

        // Turn ON Water Heater
        dev1.digitalWrite(LED_PIN_WATER_HEATER, HIGH);
        actionStates[0] = true;

        // Turn ON Automatic Thermostat
        dev1.digitalWrite(LED_PIN_AUTOMATIC_THERMOSTAT, HIGH);
        actionStates[7] = true;

        goodMorningTriggeredToday = true; // Prevent multiple executions
    }

    // Reset the trigger for the next day at midnight
    if (currentHour == 0 && currentMinute == 0) {
        goodMorningTriggeredToday = false;
    }
}


void setup() {
  Serial.begin(115200);
  timeClient.begin();
   
  pinMode(ENA_PIN, OUTPUT);
  dev1.digitalWrite(ENA_PIN, 255);  
  
  dev1.pinMode(LED_PIN_AWAY_MODE, OUTPUT);
  dev1.pinMode(LED_PIN_WATER_HEATER, OUTPUT);
  dev1.pinMode(LED_PIN_SHUTTERS_UP, OUTPUT);
  dev1.pinMode(LED_PIN_SHUTTERS_DOWN, OUTPUT);
  dev1.pinMode(LED_PIN_LIVING_ROOM, OUTPUT);
  dev1.pinMode(LED_PIN_HEATING, OUTPUT);
  dev1.pinMode(LED_PIN_COOLING, OUTPUT);
  dev1.pinMode(LED_PIN_AUTOMATIC_THERMOSTAT, OUTPUT);
  
  dev1.digitalWrite(LED_PIN_AWAY_MODE, LOW);
  dev1.digitalWrite(LED_PIN_WATER_HEATER, LOW);
  dev1.digitalWrite(LED_PIN_SHUTTERS_UP, LOW);
  dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, LOW);
  dev1.digitalWrite(LED_PIN_LIVING_ROOM, LOW);
  dev1.digitalWrite(LED_PIN_HEATING, LOW);
  dev1.digitalWrite(LED_PIN_COOLING, LOW);
  dev1.digitalWrite(LED_PIN_AUTOMATIC_THERMOSTAT, LOW);
  
  dev2.pinMode(LED_PIN_BATHROOM, OUTPUT);
  dev2.pinMode(LED_PIN_BEDROOM, OUTPUT);
  dev2.pinMode(LED_PIN_SHUTTERS_STOP, OUTPUT);
  dev2.pinMode(PHOT_UP_PIN,INPUT_PULLUP);
  dev2.pinMode(PHOT_DOWN_PIN,INPUT_PULLUP);
  
  dev2.digitalWrite(LED_PIN_BATHROOM, LOW);
  dev2.digitalWrite(LED_PIN_BEDROOM, LOW);
  dev2.digitalWrite(LED_PIN_SHUTTERS_STOP, LOW);

  // Connect to Wi-Fi //
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected.");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP()); // print ip

  // Set up routes
  server.on("/", handleRoot);


  server.on("/trigger", HTTP_GET, []() {
    int index = server.arg("index").toInt();
    bool state = server.arg("state") == "true";
    triggerStates[index - 1] = state;

  if (index == 3) { // Away Mode
        dev1.digitalWrite(LED_PIN_AWAY_MODE, state ? HIGH : LOW);

        if (state) {  // When Away Mode is activated
            //  1. Enable Shutters Down, disable Shutters Up
            dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, HIGH);
            dev1.digitalWrite(LED_PIN_SHUTTERS_UP, LOW);
            actionStates[3] = true;  // Shutters Down ON
            actionStates[1] = false; // Shutters Up OFF

            //  2. Turn All Lights OFF
            triggerStates[5] = true; // Update UI state for "All Lights OFF"
            dev1.digitalWrite(LED_PIN_LIVING_ROOM, LOW); // Example: Turn off a room light //This is removed for now

            //  3. Disable Automatic Thermostat OR turn off Heating & Cooling
            if (actionStates[7]) { // If Automatic Thermostat is ON
                dev1.digitalWrite(LED_PIN_AUTOMATIC_THERMOSTAT, LOW);
                actionStates[7] = false; // Turn OFF Auto Thermostat
            } 

            //  4. Turn OFF Heating & Cooling if they were ON
            if (actionStates[5]) { // If Heating was ON
                dev1.digitalWrite(LED_PIN_HEATING, LOW);
                actionStates[5] = false; // Turn OFF Heating
            }
            if (actionStates[6]) { // If Cooling was ON
                dev1.digitalWrite(LED_PIN_COOLING, LOW);
                actionStates[6] = false; // Turn OFF Cooling
            }
        } else {  // When Away Mode is turned OFF
            //  Reset "All Lights OFF" state
            triggerStates[5] = false; // "All Lights OFF" scenario is reset
        }
    }

    if (index == 6) { // "All Lights OFF" Button
        dev2.digitalWrite(LED_PIN_BATHROOM, LOW);
        dev1.digitalWrite(LED_PIN_LIVING_ROOM, LOW);
        dev2.digitalWrite(LED_PIN_BEDROOM, LOW);
        Serial.println("All lights turned OFF");
    }
    
    String response = "{\"index\":" + String(index) + ",\"state\":" + (state ? "true" : "false") + "}";
    server.send(200, "application/json", response);
});


  server.on("/getTriggerStates", HTTP_GET, []() { // Trigger for Schenarios page
    String json = "[";
    for (int i = 0; i < 6; i++) {
        json += triggerStates[i] ? "true" : "false";
        if (i < 5) json += ",";
    }
    json += "]";
    server.send(200, "application/json", json);
  });


  server.on("/getRoomStates", HTTP_GET, []() {
    String json = "[";
    for (int i = 0; i < 4; i++) { // Assuming 4 rooms
        json += roomStates[i] ? "true" : "false";
        if (i < 3) json += ",";
    }
    json += "]";
    server.send(200, "application/json", json);
  });


  server.on("/getActionStates", HTTP_GET, []() {
    String json;
    json.reserve(100);  
    json += "[";
    for (int i = 0; i < 19; i++) {
        json += actionStates[i] ? "true" : "false";
        if (i < 18) json += ",";
    }
    json += "]";
  server.send(200, "application/json", json);
  });

server.on("/getUpdatedStates", HTTP_GET, []() {
    String json = "[";
    json += actionStates[5] ? "true" : "false"; // Heating
    json += ",";
    json += actionStates[6] ? "true" : "false"; // Cooling
    json += ",";
    json += actionStates[7] ? "true" : "false"; // Automatic Thermostat
    json += "]";
    server.send(200, "application/json", json);
});

 

  server.on("/schedule", HTTP_GET, []() { // What happens in Schedule page
    int index = server.arg("index").toInt();
    bool state = server.arg("state") == "true";

    if (index >= 1 && index <= 2) { 
        scheduleStates[index - 1] = state; // Update the schedule state

        Serial.print("Schedule Updated: Index=");
        Serial.print(index);
        Serial.print(", State=");
        Serial.println(state ? "ON" : "OFF");



        // Send response back to UI
        String json = "{\"index\":" + String(index) + ",\"state\":" + (state ? "true" : "false") + "}";
        server.send(200, "application/json", json);
    } else {
        server.send(400, "application/json", "{\"error\":\"Invalid schedule index\"}");
    }
});


  server.on("/room", HTTP_GET, []() { 
    int index = server.arg("index").toInt(); 
    bool state = server.arg("state") == "true";
    roomStates[index - 1] = state;

    if (index == 1) { // Bedroom
        dev2.digitalWrite(LED_PIN_BEDROOM, state ? HIGH : LOW);
    }
    if (index == 2) { // Living Room & Kitchen
        dev1.digitalWrite(LED_PIN_LIVING_ROOM, state ? HIGH : LOW); // ✅ FIXED HERE
    }
    if (index == 4) { // Bathroom
        dev2.digitalWrite(LED_PIN_BATHROOM, state ? HIGH : LOW);
    }

    server.send(200, "text/plain", "Room " + String(index) + " is now " + (state ? "ON" : "OFF"));
});

    server.on("/action", HTTP_GET, []() { // What happens in Actions page
    int actionIndex = server.arg("index").toInt();
    bool state = server.arg("state") == "true";

    actionStates[actionIndex - 1] = state; 

    Serial.print("Action received: Index=");
    Serial.print(actionIndex);
    Serial.print(", State=");
    Serial.println(state ? "ON" : "OFF");

    delay(100);  // Small delay for stability

    //  Logic of Shutters UP, DOWN, and STOP
    if (actionIndex == 2 || actionIndex == 3 || actionIndex == 4) {
        if (actionIndex == 2) { // Shutters UP
            dev1.digitalWrite(LED_PIN_SHUTTERS_UP, state ? HIGH : LOW);
            dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, LOW);
            dev2.digitalWrite(LED_PIN_SHUTTERS_STOP, LOW);
        }
        if (actionIndex == 3) { // Shutters STOP
            dev1.digitalWrite(LED_PIN_SHUTTERS_UP, LOW);
            dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, LOW);
            dev2.digitalWrite(LED_PIN_SHUTTERS_STOP, state ? HIGH : LOW);
        }
        if (actionIndex == 4) { // Shutters DOWN
            dev1.digitalWrite(LED_PIN_SHUTTERS_UP, LOW);
            dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, state ? HIGH : LOW);
            dev2.digitalWrite(LED_PIN_SHUTTERS_STOP, LOW);
        }
    }


    // Water Heater Logic
    if (actionIndex == 1) {
        dev1.digitalWrite(LED_PIN_WATER_HEATER, state ? HIGH : LOW);
        waterHeaterTimerActive = state;
        if (state) waterHeaterStartTime = millis();
    }

    // Automatic Thermostat
    if (actionIndex == 7) { 
        dev1.digitalWrite(LED_PIN_AUTOMATIC_THERMOSTAT, state ? HIGH : LOW); // This will not be used from a GPIO for now
        actionStates[7] = state;

        if (state) {  // When Automatic Thermostat is ON
            actionStates[5] = false; // Disable Heating
            actionStates[6] = false; // Disable Cooling
            dev1.digitalWrite(LED_PIN_HEATING, LOW); // Disable LED of Heating
            dev1.digitalWrite(LED_PIN_COOLING, LOW); // // Disable LED of Cooling

            // Automatic Temperature Control
            temperature = readTemperature(); // Call function of readTemperature();
            if (temperature < 19.0) {
                dev1.digitalWrite(LED_PIN_HEATING, HIGH);
                actionStates[5] = true; // Enable Heating

              } else if (temperature > 23.0) {
                dev1.digitalWrite(LED_PIN_COOLING, HIGH);
                actionStates[6] = true; // Enable Cooling
                   }
        } else { 
            dev1.digitalWrite(LED_PIN_HEATING, LOW);
            dev1.digitalWrite(LED_PIN_COOLING, LOW);
            actionStates[5] = false; // Disable Heating
            actionStates[6] = false; // Disable Cooling
        }
    }

    //  Handle Manual Heating
    if (actionIndex == 5 && !actionStates[7]) { 
        dev1.digitalWrite(LED_PIN_HEATING, state ? HIGH : LOW);
        actionStates[5] = state;
        if (state) {
            dev1.digitalWrite(LED_PIN_COOLING, LOW);
            actionStates[6] = false;
        }
    }

    // Handle Manual Cooling
    if (actionIndex == 6 && !actionStates[7]) { 
        dev1.digitalWrite(LED_PIN_COOLING, state ? HIGH : LOW);
        actionStates[6] = state;
        if (state) {
            dev1.digitalWrite(LED_PIN_HEATING, LOW);
            actionStates[5] = false;
        }
    }

    // Send updated state back to UI
    String json = "{\"index\":" + String(actionIndex) + ",\"state\":" + (state ? "true" : "false") + "}";
    server.send(200, "application/json", json);
});

server.on("/getScheduleStates", HTTP_GET, []() {
    String json = "[";
    json += scheduleStates[0] ? "true" : "false"; // Good Morning
    json += ",";
    json += scheduleStates[1] ? "true" : "false"; // Good Night
    json += ",";
    json += scheduleStates[3] ? "true" : "false"; // Away Mode
    json += "]";
    server.send(200, "application/json", json);
});

server.on("/getTemperature", HTTP_GET, []() {
    temperature = readTemperature(); // Read the current "temperature"
    Serial.print("Sending Temperature: ");
    //Serial.println(temperature); // Debugging 

    String json = "{\"temperature\":" + String(temperature, 2) + "}";
    server.send(200, "application/json", json);
});

server.on("/windowMotor", HTTP_GET, []() { // The logic of the DC Motor
    bool state = server.arg("state") == "true";  //true or fasle from UI
    analogWrite(ENA_PIN, state ? 255 : 0);  // 255 = ON, 0 = OFF
    server.send(200, "text/plain", "Window motor " + String(state ? "ON" : "OFF"));
});

server.on("/getLEDStates", HTTP_GET, []() {
    String json = "[";
	json += dev1.digitalRead(LED_PIN_AWAY_MODE) ? "true" : "false"; // Away Mode
    json += ",";
	json += dev1.digitalRead(LED_PIN_AUTOMATIC_THERMOSTAT) ? "true" : "false"; // automatic thermostat
    json += ",";
    json += dev1.digitalRead(LED_PIN_WATER_HEATER) ? "true" : "false"; // Water Heater
    json += ",";
    json += dev1.digitalRead(LED_PIN_SHUTTERS_UP) ? "true" : "false"; // Blinds UP
    json += ",";
    json += dev2.digitalRead(LED_PIN_SHUTTERS_STOP) ? "true" : "false"; // Blinds STOP
    json += ",";
    json += dev1.digitalRead(LED_PIN_SHUTTERS_DOWN) ? "true" : "false"; // Blinds DOWN
    json += ",";
    json += dev1.digitalRead(LED_PIN_HEATING) ? "true" : "false"; // Heating
    json += ",";
    json += dev1.digitalRead(LED_PIN_COOLING) ? "true" : "false"; // Cooling
    json += ",";
    json += dev2.digitalRead(LED_PIN_BEDROOM) ? "true" : "false"; // Bedroom LED
    json += ",";
    json += dev2.digitalRead(LED_PIN_BATHROOM) ? "true" : "false"; // Bathroom LED
    json += ",";
    json += dev1.digitalRead(LED_PIN_LIVING_ROOM) ? "true" : "false"; // Living Room & Kitchen LED
    json += "]";
    
    server.send(200, "application/json", json);
});





  // Start server
  server.begin();
  Serial.println("HTTP server started.");
 }

void loop() {
    server.handleClient();
    yield();

    // Assigned as pull-up logic
    bool photUpBlocked = dev2.digitalRead(PHOT_UP_PIN) == HIGH;   // Όταν η δέσμη κόβεται, HIGH
    bool photDownBlocked = dev2.digitalRead(PHOT_DOWN_PIN) == HIGH; // Όταν η δέσμη κόβεται, HIGH

    // STOP Shutters when they reach UP
    if (photUpBlocked) { // When photodiodeUp is HIGH, STOP!
        dev1.digitalWrite(LED_PIN_SHUTTERS_UP, LOW);
        actionStates[1] = false; // Shutters UP OFF
    }
    if (photDownBlocked) { //  When photodiodeDown is HIGH, STOP!
        dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, LOW);
        actionStates[3] = false; // Shutters DOWN OFF
    }

    // DOWN Logic (Κατέβασμα)
    if (actionStates[3] && !photDownBlocked) {  
        dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, HIGH);
        dev1.digitalWrite(LED_PIN_SHUTTERS_UP, LOW);
    }

    // UP Logic (Ανέβασμα)
    if (actionStates[1] && !photUpBlocked) {  
        dev1.digitalWrite(LED_PIN_SHUTTERS_UP, HIGH);
        dev1.digitalWrite(LED_PIN_SHUTTERS_DOWN, LOW);
    }

    // Automatic Thermostat
    if (millis() - lastTempCheck >= tempCheckInterval) {
        handleTemperatureControl();
        lastTempCheck = millis();
    }

    // Water Heater, automatic disable after 15sec for simulation
    if (waterHeaterTimerActive && millis() - waterHeaterStartTime >= 15 * 1000) {
        dev1.digitalWrite(LED_PIN_WATER_HEATER, LOW);
        waterHeaterTimerActive = false;
        actionStates[0] = false;
        //Serial.println("Θερμοσίφωνας OFF μετά από 15 δευτερόλεπτα");
    }

    checkGoodMorningSchedule();
}

