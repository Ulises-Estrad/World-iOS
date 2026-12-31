// One 60 Hz step in world space, with the same rate limit on all axes.
static V pursuePoint(V from, V target, float limit)
{
    V delta = target - from;
    return from + delta * std::min(1.f, limit / std::max(.00001f, length3(delta)));
}

// The beam only has to turn. Project the previous direction onto Sonic's
// current range, so radial flight cannot consume any of the tracking speed.
static V trackBeam(V direction, V offset, float limit)
{
    float range = length3(offset);
    if (range < .01f) return direction;
    if (length3(direction) < .01f) return unit(offset);

    float x = XMVectorGetX(direction), z = XMVectorGetZ(direction);
    float px = XMVectorGetX(offset), pz = XMVectorGetZ(offset);
    float flat = hypotf(px, pz);
    float yaw = atan2f(x, z), pitch = atan2f(XMVectorGetY(direction), hypotf(x, z));
    float yawError = atan2f(px*z - pz*x, px*x + pz*z);
    float pitchError = atan2f(XMVectorGetY(offset), flat) - pitch;

    // Limit each component before sharing the overall speed budget. A long
    // sideways chase must still respond immediately to a climb or dive.
    float lateralRange = std::max(.01f, flat);
    float side = std::clamp(yawError * lateralRange, -limit, limit);
    float rise = std::clamp(pitchError * range, -limit, limit);
    float scale = limit / std::max(limit, hypotf(side, rise));
    yaw += side * scale / lateralRange;
    pitch += rise * scale / range;
    return v(sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch));
}

// Limit heading change independently of travel speed.
static V turnShot(V velocity, V correction, float limit)
{
    V step = correction * std::min(1.f, limit / std::max(.00001f, length3(correction)));
    return unit(unit(velocity) + step) * length3(velocity);
}

struct Rock
{
    V pos = v(), speed = v();
    float radius = 0;
    int age = 0, broken = 0;
    bool passed = false;
    V aim = v();

    void advance(V player)
    {
        // Keep the throw's original horizontal aim. Follow climbs and dives
        // until the final eight ticks, when the throw is committed.
        if (length3(aim - pos) > 8.f * length3(speed) && dot3(speed, aim - pos) > 0.f)
        {
            aim = pursuePoint(aim, XMVectorSetY(aim, XMVectorGetY(player)), .26f);
            speed = turnShot(speed, (unit(aim - pos) - unit(speed)) * .55f, .014f);
        }
        pos = pos + speed;
    }
};

struct Seeker
{
    V pos, speed, trail, lastLine;
    int age = 0;
    float radius = 2.68f * .049f;
    bool passed = false;

    static constexpr int MinSpeed = 44, MaxSpeed = 51;
    int lifetime = 0;
    static_assert(MinSpeed * .01f > TitanFlight::Cruise && MaxSpeed * .01f < TitanFlight::Boost);

    static Seeker fire(V head, V target, int pace, int index, V center, float edge)
    {
        // Successive heads send a high, low and central shot. The fan closes
        // as the shots converge on the live position from different heights.
        float spread = float(index % 3 - 1) * std::min(24.f, .35f * length3(target - head));
        V line = target - head + v(0, spread, 0);
        // Intersect the launch ray with the outer arena. Turning cannot
        // renew the travel budget or give faster shots extra range.
        V direction = unit(line), offset = head - center;
        float along = dot3(offset, direction);
        float distance = std::sqrt(std::max(0.f, along*along + edge*edge - dot3(offset,offset))) - along;
        float speed = pace * .01f;
        Seeker shot{head, direction * speed, head, unit(target - head)};
        shot.lifetime = std::max(1, int(std::ceil(distance / speed)));
        return shot;
    }
    void advance(V player)
    {
        V offset = player - pos;
        if (dot3(speed, offset) > 0.f)
        {
            // Steer with the change in line of sight, plus a small pull
            // toward the player. A shot that flies past cannot turn back.
            V line = unit(offset);
            V correction = (line - lastLine) * 2.6f + (line - unit(speed)) * .019f;
            speed = turnShot(speed, correction, .046f);
            lastLine = line;
        }
        pos = pos + speed;
    }
};
