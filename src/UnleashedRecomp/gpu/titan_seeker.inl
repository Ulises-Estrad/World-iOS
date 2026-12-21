struct Seeker
{
    V pos, speed, trail;
    int age = 0;
    float radius = 2.68f * .049f;
    bool passed = false;
    int coastTicks = 10;
    bool committed = false;

    // Intercept a moving target in simulation ticks. Use measured movement so
    // the arena floor, walls, and the end of knockback affect the prediction.
    // Once the shot commits, a late change of course can slip past it.
    void steer(V target, V movement)
    {
        if (committed) return;
        V offset = target - pos;
        const float range2 = dot3(offset,offset);
        if (range2 < 1.e-8f || dot3(speed,offset) <= 0.f)
        {
            committed = true;
            return;
        }
        const float pace2 = dot3(speed,speed);
        const float travel = length3(movement);
        if (travel > TitanFlight::Boost) movement = movement * (TitanFlight::Boost/travel);
        const float gap = pace2 - dot3(movement,movement);
        const float along = dot3(offset,movement);
        // Even the slowest projectile is faster than a full boost.
        const float eta = (along + std::sqrt(along*along + gap*range2))/gap;
        const V desired = unit(offset + movement * std::min(eta,24.f));
        const float pace = std::sqrt(pace2);
        V heading = speed * (1.f/pace);
        const V correction = desired - heading;
        const float error = length3(correction);
        // Bound angular change, preserving projectile speed and the muzzle
        // direction at launch. Never pull a passing shot back into the camera.
        const float limit = .025f + .022f * ease(age/20.f);
        if (error > .00001f)
            speed = unit(heading + correction * std::min(1.f,limit/error)) * pace;
        committed = eta <= coastTicks;
    }
};
