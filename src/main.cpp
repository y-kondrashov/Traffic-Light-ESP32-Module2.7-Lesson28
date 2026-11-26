#include <Arduino.h>

// GPIO pins
constexpr uint8_t RED_LED_PIN = 4;
constexpr uint8_t YELLOW_LED_PIN = 6;
constexpr uint8_t GREEN_LED_PIN = 16;

// Time in milliseconds
constexpr uint32_t SERIAL_BAUD_RATE = 115200;
constexpr uint32_t STOP_DURATION_MS = 40000;
constexpr uint32_t START_WARNING_DURATION_MS = 1000;
constexpr uint32_t GO_DURATION_MS = 30000;
constexpr uint32_t FINISH_WARNING_DURATION_MS = 3000;
constexpr uint32_t YELLOW_STOP_DURATION_MS = 3000;
constexpr uint32_t GREEN_BLINK_INTERVAL_MS = 500;
constexpr uint32_t STATUS_INTERVAL_MS = 1000;

// Set to true to run the special flashing yellow mode
bool flashingYellowMode = false;

// LED state
enum class LedState : uint8_t
{
    Off,
    On
};


// Traffic light order
enum class TrafficPhase : uint8_t
{
    Stop,
    StartWarning,
    Go,
    FinishWarning,
    YellowStop
};

class TrafficLight final
{
public:
    // Set up the LED pins and start with the red light.
    void begin(const uint32_t now)
    {
        pinMode(RED_LED_PIN, OUTPUT);
        pinMode(YELLOW_LED_PIN, OUTPUT);
        pinMode(GREEN_LED_PIN, OUTPUT);

        writePin(RED_LED_PIN, LedState::Off);
        writePin(YELLOW_LED_PIN, LedState::Off);
        writePin(GREEN_LED_PIN, LedState::Off);

        lastStatusAt_ = now;
        enterPhase(TrafficPhase::Stop, now);
    }
    // Update the light phase and print status when needed
    void update(const uint32_t now)
    {
        if (updateFlashingYellow(now))
        {
            updateStatus(now);
            return;
        }

        updatePhase(now);
        updateStatus(now);
    }

private:
    TrafficPhase phase_ = TrafficPhase::Stop;
    uint32_t phaseStartedAt_ = 0;
    uint32_t lastStatusAt_ = 0;

    // current LED states for logging and updates
    LedState red_ = LedState::Off;
    LedState yellow_ = LedState::Off;
    LedState green_ = LedState::Off;

    // Flashing yellow for uncontrolled crossing
    bool updateFlashingYellow(const uint32_t now)
    {
        if (!flashingYellowMode)
        {
            return false;
        }

        const bool yellowOn = ((now / GREEN_BLINK_INTERVAL_MS) % 2) == 0;
        setLeds(LedState::Off, yellowOn ? LedState::On : LedState::Off,
                LedState::Off);
        return true;
    }

    static uint32_t phaseDurationMs(const TrafficPhase phase)
    {
        // own duration
        switch (phase)
        {
        case TrafficPhase::Stop:
            return STOP_DURATION_MS;
        case TrafficPhase::StartWarning:
            return START_WARNING_DURATION_MS;
        case TrafficPhase::Go:
            return GO_DURATION_MS;
        case TrafficPhase::FinishWarning:
            return FINISH_WARNING_DURATION_MS;
        case TrafficPhase::YellowStop:
            return YELLOW_STOP_DURATION_MS;
        }
        return STOP_DURATION_MS;
    }

    static const char *phaseName(const TrafficPhase phase)
    {
        switch (phase)
        {
        case TrafficPhase::Stop:
            return "STOP";
        case TrafficPhase::StartWarning:
            return "START WARNING";
        case TrafficPhase::Go:
            return "GO";
        case TrafficPhase::FinishWarning:
            return "FINISH WARNING";
        case TrafficPhase::YellowStop:
            return "YELLOW STOP";
        }
        return "UNKNOWN";
    }

    static const char *ledStateName(const LedState state)
    {
        return state == LedState::On ? "ON" : "OFF";
    }

    static void writePin(const uint8_t pin, const LedState state)
    {
        // HIGH and LOW for the physical pin values
        digitalWrite(pin, state == LedState::On ? HIGH : LOW);
    }

    void setLeds(const LedState red, const LedState yellow, const LedState green)
    {
        // Update and report only LEDs that changed state
        if (red != red_)
        {
            red_ = red;
            writePin(RED_LED_PIN, red_);
            Serial.printf("LED red: %s\n", red_ == LedState::On ? "ON" : "OFF");
        }

        if (yellow != yellow_)
        {
            yellow_ = yellow;
            writePin(YELLOW_LED_PIN, yellow_);
            Serial.printf("LED yellow: %s\n", yellow_ == LedState::On ? "ON" : "OFF");
        }

        if (green != green_)
        {
            green_ = green;
            writePin(GREEN_LED_PIN, green_);
            Serial.printf("LED green: %s\n", green_ == LedState::On ? "ON" : "OFF");
        }
    }

    void enterPhase(const TrafficPhase nextPhase, const uint32_t now)
    {
        // save the start time so phase timing does not depend on delays
        phase_ = nextPhase;
        phaseStartedAt_ = now;
        Serial.printf("Traffic light phase: %s\n", phaseName(phase_));

        switch (phase_)
        {
        // Set the lights to match the new phase
        case TrafficPhase::Stop:
            setLeds(LedState::On, LedState::Off, LedState::Off);
            break;
        case TrafficPhase::StartWarning:
            setLeds(LedState::On, LedState::On, LedState::Off);
            break;
        case TrafficPhase::Go:
            setLeds(LedState::Off, LedState::Off, LedState::On);
            break;
        case TrafficPhase::FinishWarning:
            setLeds(LedState::Off, LedState::Off, LedState::Off);
            break;
        case TrafficPhase::YellowStop:
            setLeds(LedState::Off, LedState::On, LedState::Off);
            break;
        }
    }
    // Update traffic light
    void updatePhase(const uint32_t now)
    {
        const uint32_t elapsed = now - phaseStartedAt_;

        if (elapsed >= phaseDurationMs(phase_))
        {
            switch (phase_)
            {
            case TrafficPhase::Stop:
                enterPhase(TrafficPhase::StartWarning, now);
                break;
            case TrafficPhase::StartWarning:
                enterPhase(TrafficPhase::Go, now);
                break;
            case TrafficPhase::Go:
                enterPhase(TrafficPhase::FinishWarning, now);
                break;
            case TrafficPhase::FinishWarning:
                enterPhase(TrafficPhase::YellowStop, now);
                break;
            case TrafficPhase::YellowStop:
                enterPhase(TrafficPhase::Stop, now);
                break;
            }
            return;
        }

        if (phase_ == TrafficPhase::FinishWarning)
        {
            // Toggle green every 500 ms
            const bool greenOn = ((elapsed / GREEN_BLINK_INTERVAL_MS) % 2) != 0;
            setLeds(LedState::Off, LedState::Off,
                    greenOn ? LedState::On : LedState::Off);
        }
    }

    void updateStatus(const uint32_t now)
    {
        if (now - lastStatusAt_ < STATUS_INTERVAL_MS)
        {
            return;
        }

        lastStatusAt_ = now;
        const uint32_t elapsed = now - phaseStartedAt_;

        // Print to Serial Monitor
        const uint32_t remaining = phaseDurationMs(phase_) - elapsed;

        Serial.printf(
            "Status: %s | red=%s yellow=%s green=%s | remaining=%lu ms\n",
            phaseName(phase_),
            ledStateName(red_),
            ledStateName(yellow_),
            ledStateName(green_),
            static_cast<unsigned long>(remaining / 1000));
    }
};


TrafficLight &trafficLight()
{
    // traffic light controller
    static TrafficLight instance;
    return instance;
}

void setup()
{
    Serial.begin(SERIAL_BAUD_RATE);
    trafficLight().begin(millis());
}

void loop()
{
    trafficLight().update(millis());
}
