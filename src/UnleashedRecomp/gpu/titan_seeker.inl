struct Seeker
{
    V pos, speed, trail;
    int age = 0;
    float radius = 2.68f * .049f;
    bool passed = false;
    bool committed = false;

    V advance(V target, V step, V eye)
    {
        if (committed) return pos + speed;
        V offset = target - pos;
        float range = length3(offset);
        float pace = length3(speed);
        if (range < .0001f || dot3(speed,offset-step) <= 0.f)
        {
            committed = true;
            return pos + speed;
        }
        V aim = offset * (1.f / range);
        // Commit about a third of a second out. Cover a direct rush at
        // Gaia's eye, but never lead a strafe or turn after the break.
        if (range <= pace * 20.f)
        {
            committed = true;
            V inward = eye - target;
            float d2 = dot3(inward, inward);
            float approach = dot3(step, inward);
            if (approach > 0.f && d2 > .001f)
            {
                V rush = inward * (approach / d2);
                float closing = pace - dot3(aim, rush);
                if (closing > .01f)
                    aim = unit(offset + rush * (range / closing));
            }
        }
        speed = aim * pace;
        return pos + speed;
    }
};
