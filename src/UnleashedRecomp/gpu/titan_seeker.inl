struct Seeker
{
    V pos, speed, trail;
    int age = 0;
    float radius = 2.68f * .049f;
    bool passed = false;
    V lastStep{};
    bool committed = false;

    // Follow the current position until the last short stretch. A shot
    // that has passed Sonic continues forward.
    V advance(V target, V step)
    {
        if (committed) return pos + speed;
        V offset = target - pos;
        float range = length3(offset);
        float pace = length3(speed);
        if (range < .0001f || dot3(speed,offset - step) <= 0.f)
        {
            committed = true;
            return pos + speed;
        }
        V aim = offset * (1.f / range);
        // A sharp late break can shake the lock. Straight flight keeps
        // the bolt steering all the way through the contact sweep.
        if (age > 0 && range <= pace * 10.f && length3(step - lastStep) > .12f)
        {
            committed = true;
            return pos + speed;
        }
        lastStep = step;
        speed = aim * pace;
        // Stop at the target for the swept collision test on the impact tick.
        return range <= pace ? target : pos + speed;
    }
};
