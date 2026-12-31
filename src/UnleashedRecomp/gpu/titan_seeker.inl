struct Seeker
{
    V pos, speed, trail;
    int age = 0;
    float radius = 2.68f * .049f;
    bool passed = false;

    // Aim once at launch. A boost can outrun even the fastest shot.
    static constexpr int MinSpeed = 44, MaxSpeed = 51;
    static constexpr int Lifetime = 360; // 158 units even at minimum speed
    static_assert(MinSpeed * .01f > TitanFlight::Cruise && MaxSpeed * .01f < TitanFlight::Boost);

    static Seeker fire(V head, V target, int pace)
    {
        return {head, unit(target - head) * (pace * .01f), head};
    }
    void advance() { pos = pos + speed; }
};
