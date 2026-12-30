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
        // Fly the last few ticks without steering. Solve for time to
        // intercept along the predicted path, including head-on boosts.
        if (range <= pace * 4.f)
        {
            committed = true;
            // Lead a rush toward the eye, but limit sideways tracking to
            // cruising speed. A lateral boost can outrun that prediction.
            V inward = eye - target;
            float d2 = dot3(inward,inward);
            V radial = d2 > .001f ? inward * (dot3(step,inward) / d2) : step;
            V lateral = step - radial;
            float drift = length3(lateral);
            constexpr float tracking = TitanFlight::Cruise;
            if (drift > tracking)
                lateral = lateral * (tracking / drift);
            V lead = radial + lateral;
            // The swept collision starts at the previous player position.
            V start = offset - step;
            float a = pace * pace - dot3(lead,lead);
            float b = dot3(start,lead);
            if (a > .0001f)
                aim = unit(start + lead * ((std::sqrt(b*b + a*dot3(start,start)) + b) / a));
        }
        speed = aim * pace;
        return pos + speed;
    }
};
