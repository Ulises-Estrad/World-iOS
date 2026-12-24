static void cityWorld(Phoenix::Scene &s, Phoenix::Fight &b, Rig &rig, float seconds, Animate &anim)
{
    using namespace Phoenix;
    using C=Fight::Move;
    using P=Phase;
    const auto &q=b.city;
    C step=q.move;
    bool mage=b.wizard(), enter=b.phase==P::Arrival, down=b.phase==P::Down||b.phase==P::Results;
    const float t=float(b.effectFrame()),beat=float(b.cityContact());
    const float size=mage?Fight::MageSize:Fight::GuardianSize;
    const Vec forward=unit(flat(b.bird-b.sonic),-Z),right=cross(forward,Y);
    const bool split=b.copies();
    const float wide=b.spread();
    s.count=0;s.fire=0;s.playerRoot=b.sonic;s.lightOrigin=b.bird;
    Vec eye{},target{};
    float fov=58.f+4*b.boostWeight+wide*4;
    Phoenix::Camera::pursuit(b.sonic,b.bird,b.heading,8.15f+1.2f*b.boostWeight,2.15f,2.56f,.105f,eye,target);
    if(step==C::Power||step==C::Heal){
        float w=Phoenix::ease(t/30)*(1-Phoenix::ease((t-124)/38.f));
        target+=Y*(1.95f*w);fov+=w*8.f;
    }
    if(enter){
        float handoff=Phoenix::ease((t-222)/56);
        // Blend to the pursuit camera on the live player, including the
        // last part of the Guardian dodge.
        Vec lens;Vec focus;
        if(mage){
            // Keep the skyline in shot as he falls. Follow the flourish only
            // after he has reached his hovering height.
            float u=Phoenix::ease((t-75)/125.f);
            lens=radial(.46f-.08f*Phoenix::ease(t/200.f))*(45.1f-3.2f*u)+Y*(5.7f-2.3f*u);
            fov+=8*(1-Phoenix::ease((t-69)/82.f));
            focus=Y*(23.2f-8.f*Phoenix::ease((t-32)/89.f)+6*Phoenix::ease((t-137)/34)*(1-Phoenix::ease((t-189)/34)));
        }else{
            // Hold the lens just above the actual paving. Pitch up to
            // track the fall, then pan across to the hammer's contact.
            float high=1-Phoenix::ease((t-19)/18.f);
            lens=radial(-.54f+.27f*Phoenix::ease(t/207.f))*(42.f+5*high-3*Phoenix::ease((t-115)/74.f))+Y*(1.55f+1.72f*Phoenix::ease((t-76)/29.f));
            focus=Y*(8.45f+32*high)+Z*(3+10*Phoenix::ease((t-82)/33.f));
            // Leave space on the far side of the hammer for Sonic's dodge.
            const float framing=Phoenix::ease((t-16)/18.f);
            const float dodge=Fight::guardianSidestep(t);
            focus.x+=4.2f*framing+1.3f*dodge;
            lens+=Z*Fight::guardianEntryZ(t);
            focus+=Z*Fight::guardianEntryZ(t);
            fov+=(high*6+6*Phoenix::ease((t-70)/35.f)+3*framing+3.5f*dodge)*(1-handoff);
        }
        eye=lerp(lens,eye,handoff);target=lerp(focus,target,handoff);
    }
    if(step==C::Staff||step==C::Leap||step==C::Storm){
        float w=Phoenix::ease((t-q.stepTicks)/34.f)*(1-Phoenix::ease((t-(step==C::Staff?b.secondContact():step==C::Storm?125:beat))/38));
        eye=eye-forward*(1.6f*w);
        target+=Y*(step==C::Storm?-.38f:1.10f)*w;
        fov+=w*7;
    }
    if(step==C::Finish||down){
        const Vec front=b.axis, left=cross(Y,front);
        const float a=down?b.lastImpact()+t:t;
        const Vec root=flat(b.bird);
        if(mage){
            // Follow a single rising arc. Keep both the caster and the
            // outside lane in frame instead of cutting to the old strike shot.
            auto u=[&](float start,float end){return Phoenix::ease((a-start)/(end-start));};
            const float hit=Fight::SlamHit, low=Fight::LiftHit, roof=hit+Fight::RoofHit;
            float rise=u(low-6,Fight::HighStart-3), first=u(0,low);
            float turn=u(Fight::LowEnd,Fight::HighStart+8);
            float drop=Fight::slamDrop(a-hit), settle=u(roof-1,roof+37);
            float brace=u(Fight::HighEnd,hit+5);
            float azimuth=-.23f+.37f*first+.55f*turn+.31f*u(Fight::HighEnd,hit+17)-.96f*u(hit+16,roof+40);
            float pitch=.25f-.38f*u(10,low+10)+.45f*u(low+8,Fight::HighStart+5)
                        -.36f*u(Fight::HighEnd-2,hit+5)+.245f*drop;
            Vec viewDir=front*std::cos(azimuth)+left*std::sin(azimuth);
            float range=34.5f-4.6f*first+6.9f*u(low-8,low+7)-3.5f*turn+3.5f*brace;
            float follow=9.08f+2.39f*first+24.55f*rise+2.15f*u(Fight::HighEnd-1,hit)-30.7f*drop;
            Vec focus=root+Y*follow;
            focus+=cross(Y,viewDir)*(3.6f*u(low-10,low+14)*(1-u(low+16,Fight::HighStart+6)));
            Vec lens=focus+(viewDir*std::cos(pitch)+Y*std::sin(pitch))*range;
            float relax=u(roof+20,roof+64);
            // Converge to the ordinary chase camera before steering resumes.
            float handoff=b.finalRound()?0.f:u(roof+40,hit+Fight::MageRecover);
            Vec outro=root+front*35.f+left*3.8f+Y*15.3f;
            Vec anchor=root+Y*(6+2*settle);
            eye=lerp(lerp(lens,outro,relax),eye,handoff);
            target=lerp(lerp(focus,anchor,relax),target,handoff);
            float aperture=51.f+5.f*u(low-7,low+11)-6.5f*turn+5.1f*brace;
            fov=std::lerp(std::lerp(aperture,49.f,relax),fov,handoff);
        }else{
            if(b.phase==P::Rush && b.guardianAge()<0){
                // Look down the attack axis rather than chasing every feint.
                const auto mark=Fight::guardianMark(t);
                target=b.guardianCenter(t)+Y*.50f;
                eye=target-front*mark.distance;
                fov=55.f;
            }else{
                // One continuous two-shot. A low three-quarter angle keeps
                // the far-side hover clear of both forearms as they plant.
                const float age=a-b.lastImpact();
                const float drift=Phoenix::ease((age-8.f)/116.f);
                const float back=b.finalRound()?0.f:Phoenix::ease((age-132.f)/(Fight::GuardianReturn-132.f));
                const float sign=b.guardianCameraSide(q.returnPoint);
                Vec flank=left*sign;
                Vec wideEye=b.guardianCamera(q.returnPoint,drift);
                Vec wideAim=root+front*(-.38f+.7f*drift)+flank*1.25f+Y*(6.68f-1.29f*drift);
                if(back>0){
                    // Orbit outside the body on the way back to gameplay.
                    Vec a0=flat(wideEye-root),a1=flat(eye-root);
                    float phi=std::atan2(dot(a0,flank),dot(a0,front));
                    float end=std::atan2(dot(a1,flank),dot(a1,front));
                    if(end<0)end+=Pi*2;
                    float yaw=std::lerp(phi,end,back);
                    eye=root+(front*std::cos(yaw)+flank*std::sin(yaw))*std::lerp(len(a0),len(a1),back)
                       +Y*std::lerp(wideEye.y,eye.y,back);
                }else eye=wideEye;
                target=lerp(wideAim,target,back);fov=std::lerp(44.5f,fov,back);
            }
        }
    }
    if(b.phase==P::Fall){eye.y=std::max(eye.y,4.f);target=lerp(b.sonic,b.bird,.19f);}
    if(b.view.blend>0 && Fight::canFight(b.phase))s.camera.orbitPlayer(b,eye,target,fov,b.view.blend);
    float shotRoll=0;
    if(mage && (step==C::Finish||down)){
        float k=down?b.lastImpact()+t:t;
        shotRoll=-.045f*Phoenix::ease((k-Fight::LowEnd)/16.f)
                    +.084f*Phoenix::ease((k-Fight::LiftHit)/38.f)
                    -.039f*Phoenix::ease((k-Fight::HighEnd)/22.f);
    }
    float shake=0;
    if(down)shake+=.56f*(1-Phoenix::ease(t/17.f));
    if(mage && down && t>=Fight::RoofHit)shake+=.58f*(1-Phoenix::ease((t-Fight::RoofHit)/14));
    if(mage && step==C::Finish && t>=Fight::LiftHit)
        shake+=.27f*(1-Phoenix::ease((t-Fight::LiftHit)/10));
    for(auto &d:q.dust)shake+=d.power*(1-Phoenix::ease((b.tick-d.at)/23.f));
    if(q.release<=b.tick && (step==C::Thunder||step==C::Storm))shake+=.72f*(1-Phoenix::ease((b.tick-q.release)/9.f));
    target+=Vec{std::sin(b.tick*1.9f),std::sin(b.tick*2.67f),std::cos(b.tick*1.35f)}*(shake*.79f);
    eye.y=std::max(.82f,eye.y+.29f*shake*std::cos(t*1.96f));
    s.camera.aim(eye,target,fov);
    if(shotRoll!=0){
        Vec across=s.camera.right,up=s.camera.up;
        s.camera.right=across*std::cos(shotRoll)+up*std::sin(shotRoll);
        s.camera.up=up*std::cos(shotRoll)-across*std::sin(shotRoll);
    }
    if(b.phase==P::Results)s.resultMark=s.camera.victory(b,seconds);

    rig.beginSample(b.tick,q.t,enter?0:step==C::Guarded?7:step==C::Dizzy?16:mage&&down?8:13);
    rig.layer("guard",b.tick/60.f,1,true);
    auto clip=[&](const char *n,float frame,float weight=1.f){rig.layer(n,std::max(0.f,frame)/60.f,Phoenix::sat(weight),false);};
    float at=0, daze=0;
    float descent=Phoenix::sat(t/116.f);
    const float air=28.f*(1-descent)*(1-.12f*descent-.88f*descent*descent);
    float altitude=mage?2.25f+.40f*std::sin(b.tick*.052f):0;
    if(enter){
        if(!mage){
            float lift=Phoenix::ease((t-142.f)/16.f);
            // Crossfade the two crouched poses directly. Fading both
            // against guard inserts a second, unwanted hammer lift.
            if(t<158.f)clip("enter",t);
            clip("introRecover",116.f+std::max(0.f,t-158.f),lift*(1-Phoenix::ease((t-207.f)/16.f)));
        }
        if(mage){
            float f=t<129?t*.76f:98.04f+(t-129)*1.48f;
            clip("enter",f,1-Phoenix::ease((t-201)/36.f));
            altitude=air+2.25f;
        }
    }else if(step==C::Power||step==C::Heal)clip(step==C::Power?"power":"cure",t*1.34f,1-Phoenix::ease((t-142)/20.f));
    else if(step==C::Fire||step==C::Thunder){
        bool fire=step==C::Fire;
        float f=t<94?t*1.24f:116.56f+(t-94)*.19f+4.f*std::sin((t-94)*.15f);
        clip(fire?"fire":"thunder",f,1-Phoenix::ease((t-327)/33));
    }else if(step==C::Staff){
        float a=b.cityContact(),d=b.secondContact();
        float flow=t<a?t*170/a:170+(t-a)*1.36f;
        float blend=Phoenix::ease((t-a-44)/23);
        clip("staff",flow);
        clip("swipe",t<d?52*Phoenix::sat((t-a-44)/(d-a-44)):52+(t-d)*1.2f,blend);
        float lift=Phoenix::ease((t-a-37)/47)*(1-Phoenix::ease((t-d)/26.f));
        altitude+=(std::max(0.f,q.strike.y-9.29f)-altitude)*lift;
    }else if(b.heavy()||step==C::Charge){
        const float action=std::max(0.f,t-q.stepTicks);
        if(step==C::Charge){
            // Planted anticipation, the airborne shoulder take and its
            // authored recovery. Blend out before returning to guard.
            const float go=beat-Fight::RunIn;
            float launch=Phoenix::ease((t-go+5.f)/8.f);
            float recover=Phoenix::ease((t-beat)/20.f);
            float end=Phoenix::ease((t-beat-14.f)/12.f);
            clip("charge",std::min(54.f,54.f*action/(go-q.stepTicks)),(1-end)*Phoenix::ease(action/9.f));
            clip("charge",60.f+std::fmod(std::max(0.f,t-go),16.f),launch*(1-recover));
            clip("charge",124.f+16.f*recover,recover*(1-end));
            // The launch pose is airborne even on its first key. Keep the
            // hips and legs in their weight-bearing stance until liftoff.
            const auto &base=rig.clips.at("guard");
            const int left=rig.id.at("Thigh1_L"),rightLeg=rig.id.at("Thigh1_R");
            float off=launch*(1-recover);
            for(int i=0;i<rig.N;i++)
                if(i==rig.id.at("Hips")||rig.child(i,left)||rig.child(i,rightLeg))
                    rig.pose[i]=Rig::interpolate(base[i],rig.pose[i],off);
        }else{
            const float key=step==C::Fist?80.f:104.f;
            at=t<beat?key*action/(beat-q.stepTicks):key+(t-beat)*Fight::RecoveryRate;
            clip(step==C::Hammer?"hammer":step==C::Leap?"leap":"fist",at,
                 1-Phoenix::ease((at-(step==C::Fist?114:158))/22.f));
        }
        if(q.stepTicks && action<10){
            float cycles=q.stride/Fight::GuardianStride;
            rig.layer("walk",cycles-std::floor(cycles),q.walkWeight*(1-Phoenix::ease(action/10)),true);
        }
    }else if(step==C::Storm)clip("storm",t);
    else if(step==C::Guarded)clip("block",std::min(48.f,t*1.73f),1-Phoenix::ease((t-48)/13));
    else if(step==C::Dizzy||step==C::Finish){
        float age=float(b.tick-b.tiredStart);
        if(mage){
            // While open to attacks, breathe slowly on the idle take.
            // Save damage_shock for the lift on the four rising spears.
            float lift=step==C::Finish?Phoenix::ease((t-Fight::LiftHit+2)/10.f):0.f;
            float settle=Phoenix::ease(age/32.f);
            float release=step==C::Dizzy?Phoenix::ease((age-Fight::BurnoutTicks+26)/25.f):0.f;
            daze=settle*(1-lift)*(1-release);
            rig.layer("guard",age*.24f/60.f,1-release,true);
            clip("recoil",std::min(40.f,age*.72f),1-Phoenix::ease((age-4)/28));
            if(lift>0)rig.layer("stun",(t-Fight::LiftHit+2)*.61f/60.f,lift,true);
            altitude=2.4f-1.96f*settle*(1-release)+.17f*std::sin(age*.038f);
        }else{
            // The recoil subsides into the standing wait. The original
            // knockdown and floor loop are reserved for the Triangle hit.
            clip("recoil",age*1.48f,1-Phoenix::ease((age-10)/17.f));
            daze=Phoenix::ease((age-8.f)/18.f);
            if(step==C::Finish)daze*=1-Phoenix::ease((t-Fight::GuardianContact)/Fight::GuardianFlurry);
            else daze*=1-Phoenix::ease((age-Fight::BurnoutTicks+21)/20.f);
        }
    }else if(down){
        if(mage){
            float up=b.finalRound()?0:Phoenix::ease((t-Fight::MageRecover+44)/44.f);
            float time=std::min(1.f,t/Fight::RoofHit);
            float after=std::max(0.f,t-Fight::RoofHit);
            float fall=t<Fight::RoofHit?time*(162.f-56.f*time):106.f+after+std::min(after,18.f);
            clip("dead",fall,1-up);
            altitude=(1-Phoenix::ease(time))*.47f+2.25f*up;
        }else{
            // The last part of ptra_dead transfers the weight onto the hands.
            // Stay in its authored floor loop on the final hit. The compatible
            // get-up is only needed in rounds one and two.
            float fall=52.f+std::max(0.f,t-10.f)*1.09f;
            clip("kneel",std::min(fall,115.f));
            rig.layer("stun",(t-69)/60.f,Phoenix::ease((t-69)/25.f),true);
            if(!b.finalRound())clip("awake",t-132,Phoenix::ease((t-119)/13));
        }
    }
    if(step==C::Finish && mage && t>Fight::LiftHit-2){
        float age=t-Fight::LiftHit+2;
        float reaction=Phoenix::ease(age/8.f)*(1-Phoenix::ease((age-18)/32));
        clip("recoil",std::min(40.f,age*.72f),reaction);
    }
    if(!mage && b.heavy()){
        // Near the rim, shorten the stride as the foot comes forward.
        // Once planted, the missing part of that step must not creep
        // back into the pose as the world position approaches the wall.
        const auto motion=Fight::followThrough(step);
        const float liftOff=step==C::Fist?72.f:step==C::Leap?62.f:92.f;
        if(at>liftOff && at<motion.plant){
            Vec base=step==C::Leap && t<beat?q.plant:q.origin;
            Vec end=base+motion.world(b.look);
            Vec trim=Fight::guardianPlant(end)-end;
            float weight=Phoenix::ease((at-liftOff)/(motion.impact-liftOff))-motion.fraction(at);
            rig.pose[0].p.x+=dot(trim,cross(Y,b.look))*weight/size;
            rig.pose[0].p.z+=dot(trim,b.look)*weight/size;
        }
    }
    rig.finishSample();
    if(mage){
        // The original atk_special_w includes a thrown weapon. Retain
        // its rotation through the overhead whirl but pivot at the actual
        // palm, so the drop and near swipe share the same grip as idle.
        const auto &held=rig.clips.at("guard");
        const int hand=rig.id.at("Hand_R"),wand=rig.id.at("Wand");
        const float key=step==C::Staff ? t*85.f/beat : 0.f;
        const float spin=Phoenix::ease((key-39.f)/7.f)*(1-Phoenix::ease((key-79.f)/4.f));
        for(int z=hand+1;z<rig.N;z++)if(rig.child(z,hand)){
            if(!spin)rig.pose[z]=held[z];
            else if(z!=wand)rig.pose[z]=Rig::interpolate(held[z],rig.pose[z],.57f*spin);
        }
        if(spin>0){
            auto &prop=rig.pose[wand];
            V base=XMLoadFloat4(&held[wand].q);
            V twist=XMQuaternionSlerp(base,XMLoadFloat4(&prop.q),spin);
            V arm=v(0,.75f,0);
            V pivot=XMLoadFloat3(&held[wand].p)+XMVector3Rotate(arm,base);
            prop.s=held[wand].s;
            XMStoreFloat4(&prop.q,twist);
            XMStoreFloat3(&prop.p,pivot-XMVector3Rotate(arm,twist));
        }
    }
    rig.place("",v(),1,XMMatrixIdentity());
    if(daze>0){
        // Rotate only above the planted hips. The heavy arm carries the
        // hammer with it. A shorter nod lags the longer sway at the waist.
        float d=float(b.tick-b.tiredStart);
        auto tilt=[&](const char *joint,float pitch,float yaw,float roll){
            int root=rig.id.at(joint);
            V center=rig.pos(joint);
            M delta=tr(-center)*XMMatrixRotationRollPitchYaw(pitch*daze,yaw*daze,roll*daze)*tr(center);
            for(int z=0;z<rig.N;z++)if(rig.child(z,root))rig.world[z]=rig.world[z]*delta;
        };
        float sway=std::sin(d*.049f), slump=std::sin(.073f*d-.3f);
        if(mage){
            // Let the casting arm and staff hang with the shoulder. The
            // point trails the wrist while the hat nods forward.
            float bob=std::sin(.039f*d);
            tilt("Spine_01",.34f+.061f*bob,.048f*std::sin(.024f*d),.073f*std::sin(.031f*d));
            tilt("Spine_02",.14f+.037f*bob,0,.029f*std::cos(.026f*d));
            tilt("Neck",.42f+.068f*std::sin(.039f*d-.86f),.072f*std::sin(.025f*d),0);
            tilt("UpperArm_L",-.22f,0,-.11f);
            tilt("UpperArm_R",-.22f,0,-.25f);
        }else{
        tilt("Spine",.364f+.073f*slump,.11f*sway,.148f*sway);
        tilt("Spine2",.089f+.036f*slump,-.052f*std::sin(.049f*d-.6f),.079f*std::sin(.049f*d-.45f));
        tilt("Head",.215f+.105f*std::sin(.073f*d-1.14f),.17f*std::sin(.049f*d-.94f),-.11f*sway);
        tilt("UpperArm1_R",-.23f-.11f*slump,-.054f*sway,.09f*sway);
        tilt("UpperArm1_L",-.26f-.09f*slump,.048f*sway,-.08f*sway);
        }
    }
    if(!mage && enter && t>=110.f){
        // The animation includes a small clearance between hammer and floor.
        V head=rig.pos("Hammer_Sub");
        float lock=Phoenix::ease((t-110)/2)*(1-Phoenix::ease((t-142)/16.f));
        rig.bend("Hammer_Main","Hammer_Sub",head-v(0,.67f/size,0),lock);
        // The hammer recovery originally advances along its own root
        // track. Anchor the loaded toe until the other foot takes over.
        // Solve each knee in its original plane, retaining the foot roll.
        if(t>=142.f && t<223.f){
            auto plant=[&](const char *thigh,const char *calf,const char *foot,
                           const char *toe,float at,float weight){
                if(weight<=0.f)return;
                V hip=rig.pos(thigh),knee=rig.pos(calf),ankle=rig.pos(foot);
                V goal=ankle+v(0,0,weight*(at/size-XMVectorGetZ(rig.pos(toe))));
                auto length=[](V x){return XMVectorGetX(XMVector3Length(x));};
                float a=length(knee-hip),b=length(ankle-knee);
                float reach=std::clamp(length(goal-hip),std::abs(a-b)+.0001f,a+b-.0001f);
                V dir=XMVector3Normalize(goal-hip);
                V pole=knee-hip-dir*XMVectorGetX(XMVector3Dot(knee-hip,dir));
                if(length(pole)<.0001f)return;
                float along=(reach*reach+a*a-b*b)/(2*reach);
                float height=std::sqrt(std::max(0.f,a*a-along*along));
                int joint=rig.id.at(foot);
                M original=rig.world[joint];
                rig.bend(thigh,calf,hip+dir*along+XMVector3Normalize(pole)*height,1);
                rig.bend(calf,foot,hip+dir*reach,1);
                original.r[3]=rig.world[joint].r[3];
                M restore=XMMatrixInverse(nullptr,rig.world[joint])*original;
                for(int i=joint;i<rig.N;i++)if(rig.child(i,joint))rig.world[i]=rig.world[i]*restore;
            };
            float release=1-Phoenix::ease((t-207.f)/16.f);
            float stepBack=Phoenix::ease((t-170.f)/17.f);
            plant("Thigh1_R","Calf1_R","Foot_R","Toe_R",std::lerp(2.79f,-2.16f,stepBack),
                  Phoenix::ease((t-142.f)/10.f)*release);
            plant("Thigh1_L","Calf1_L","Foot_L","Toe_L",-.34f,Phoenix::ease((t-158.f)/13.f)*release);
        }
    }
    // A knockout keeps Sonic in the attack lane longer than normal hit
    // stun. Hold the shortened shaft until he drops below the swing.
    const float releaseTicks=b.phase==P::Fall && !mage ? 38.f : 16.f;
    if(!mage && b.heavy() && t>=beat-8.f && t<beat+releaseTicks){
        // Turn only the final downswing. The hammer stays behind the back
        // on the wind-up, and the fist no longer points through the chest.
        const bool fist=step==C::Fist;
        const char *arm=fist?"UpperArm1_R":"UpperArm1_L";
        const char *endJoint=fist?"Finger_B1_R":"Hammer_Sub";
        const float dt=t-beat;
        const float weight=fist ? Phoenix::ease((dt+6.f)/3.f)*(1-Phoenix::ease((dt-8.f)/5.f))
                                : (dt<0 ? Phoenix::ease((dt+8.f)/6.f) : Phoenix::ease(1.f-dt/releaseTicks));
        // The contact point is the surface of the weapon. Keep the
        // knuckle joint and hammer pivot on the near side of that point.
        Vec mark=q.strike-flat(b.bird)-b.look*b.guardianRange().radius;
        // Keep the hammer above the contact plane on descent. Fully
        // constrain its reach before the head crosses Sonic's height.
        if(!fist && dt<0)mark.y+=11.f*Phoenix::ease(-dt/7.f);
        V goal=v(dot(mark,cross(Y,b.look))/size,mark.y/size,dot(mark,b.look)/size);
        if(fist && dt!=0){
            // Scale the authored extension as a whole. Correcting just
            // the impact key makes the fist overshoot twice on short jabs.
            V pivot=rig.pos(arm);
            float reach=XMVectorGetX(XMVector3Length(rig.pos(endJoint)-pivot))*size;
            float extension=Phoenix::sat((reach-9.f)/27.95f);
            float rest=std::min(.8f,9.f/(size*std::max(.01f,XMVectorGetX(XMVector3Length(goal-pivot)))));
            goal=pivot+(goal-pivot)*std::lerp(rest,1.f,extension);
        }
        if(weight>0){
            // Match the grip before aiming the head. Near Sonic the arm
            // folds to the side instead of compressing into the chest.
            const char *joint=fist?"ForeArm4_R":"Hammer_Main";
            V pivot=rig.pos(arm),reach=goal-pivot,forearm=rig.pos(joint)-pivot;
            float d=std::max(.001f,XMVectorGetX(XMVector3Length(reach)));
            float armSpan=XMVectorGetX(XMVector3Length(forearm));
            float endSpan=XMVectorGetX(XMVector3Length(rig.pos(endJoint)-rig.pos(joint)));
            // Preserve the knuckles and the solid part of the shaft. Only
            // the authored telescoping portions change their extension.
            if(fist)armSpan=std::min(armSpan,std::max(.94f,d-endSpan+.10f));
            else endSpan=std::min(endSpan,std::max(1.53f,d-armSpan+.06f));
            endSpan=std::min(endSpan,d+armSpan-.025f);
            armSpan=std::clamp(armSpan,std::abs(d-endSpan)+.002f,d+endSpan-.002f);
            float along=(d*d+armSpan*armSpan-endSpan*endSpan)/(2.f*d);
            float lift=std::sqrt(std::max(0.f,armSpan*armSpan-along*along));
            V axis=XMVector3Normalize(reach);
            V pole=fist?v(-1,-.22f,0):v(.58f,1,0);
            V lateral=pole-axis*XMVectorGetX(XMVector3Dot(pole,axis));
            if(XMVectorGetX(XMVector3LengthSq(lateral))<.00001f)lateral=v(0,0,1);
            V grip=pivot+axis*along+XMVector3Normalize(lateral)*lift;
            rig.bend(arm,joint,grip,weight);
            int root=rig.id.at(arm),wrist=rig.id.at(joint);
            V span=rig.pos(joint)-pivot;
            float n=std::max(.001f,XMVectorGetX(XMVector3LengthSq(span)));
            V correction=(grip-rig.pos(joint))*weight;
            for(int i=root+1;i<rig.N;i++)if(rig.child(i,root)){
                V offset=rig.world[i].r[3]-pivot;
                float f=rig.child(i,wrist)?1.f:Phoenix::sat(XMVectorGetX(XMVector3Dot(offset,span))/n);
                rig.world[i].r[3]+=correction*f;
            }
            rig.bend(joint,endJoint,goal,weight);
            if(!fist){
                int tip=rig.id.at(endJoint);
                V adjust=(goal-rig.pos(endJoint))*weight;
                for(int i=tip;i<rig.N;i++)if(rig.child(i,tip))rig.world[i].r[3]+=adjust;
            }
        }
    }
    static constexpr Color colors[]={{1,.29f,.041f},{.32f,.61f,1},{1,.16f,.50f},{.71f,.30f,1},{.23f,1,.48f}};
    Color ink=mage?colors[q.form]:Color{.38f,.65f,1};
    const int count=wide>.003f?3:1;
    if(mage && (step==C::Power || step==C::Heal)){
        // The unscaled casting take jumps high above the ordinary arena.
        // Preserve its lift without losing the face in the pursuit shot.
        const float h=altitude+size*XMVectorGetY(rig.pos("Head"));
        const float extra=std::max(0.f,h-18.f);
        altitude+=5.1f*std::tanh(extra/5.1f)-extra;
    }
    altitude+=b.spearLift();
    if(mage && down && t<Fight::RoofHit+22.f){
        // Subtract the lift authored into the old airborne death take.
        // The animated spine and staff share this continuous descent.
        float drop=Fight::slamDrop(t);
        float target=std::lerp(35.76f,2.20f,drop);
        // The death take has a second hop. While the spear is pinning
        // the torso, settle the robe and arm without replaying that lift.
        const float after=t-Fight::RoofHit;
        target-=.12f*Phoenix::ease(after/10.f);
        target-=.14f*Phoenix::ease(after/2.f)*(1-Phoenix::ease((after-2.f)/5.f));
        float root=target-size*XMVectorGetY(rig.pos("Spine_02"));
        altitude=std::lerp(root,altitude,Phoenix::ease((after-15.f)/7.f));
    }
    float gripAlong=.75f;
    if(mage){
        // Work in model space. The staff runs along +Y, from the butt
        // at zero to the gemstone at 1.21. The guard clip closes the
        // right thumb, index and middle finger around the .75 cross section.
        const int hand=rig.id.at("Hand_R"),wand=rig.id.at("Wand");
        auto shaft=[&](float y){
            return XMVectorSetW(XMVector3TransformCoord(v(0,y,0),rig.world[wand]),0);
        };
        auto turn=[&](int root,V center,M rotation){
            auto delta=tr(-center)*rotation*tr(center);
            for(int z=root;z<rig.N;z++)if(rig.child(z,root))rig.world[z]=rig.world[z]*delta;
        };
        // Wrap the thumb around the shaft. The wide part of the original
        // thumb otherwise sits on the axis when seen from the palm side.
        V axisY=rig.world[wand].r[1];
        turn(rig.id.at("Thumb01_R"),rig.pos("Thumb01_R"),XMMatrixRotationAxis(axisY,.52f));
        turn(rig.id.at("Thumb02_R"),rig.pos("Thumb02_R"),XMMatrixRotationAxis(axisY,-.61f));
        auto reach=[&](V delta){
            // Share any remaining reach across the forearm, wrist and
            // fingers. Each descendant, including Wand, moves once.
            int elbow=rig.id.at("ForeArm_R");
            for(int z=elbow;z<rig.N;z++)if(rig.child(z,elbow))
                rig.world[z].r[3]+=delta*(rig.child(z,hand)?1.f:.46f);
        };
        if(daze>0){
            // Let the heavy crystal hang outside the sleeve, with the
            // bend in the wrist instead of a rotation about the far end.
            V dir=v(-.77f,.56f,.29f+.09f*std::sin(.039f*(b.tick-b.tiredStart)));
            turn(hand,rig.pos("Hand_R"),aim(rig.world[wand].r[1],dir,daze));
        }
        if(step==C::Staff){
            const bool drop=t<beat+48;
            const float dt=t-(drop?beat:b.secondContact());
            const float action=Phoenix::ease(1-std::abs(dt)/(drop?14.f:11.f));
            // Slide along the shaft for reach, never across the palm.
            gripAlong-= (drop?.51f:.25f)*Phoenix::ease(1-std::abs(dt)/(drop?35.f:22.f));
            rig.world[wand].r[3]+=rig.world[wand].r[1]*(.75f-gripAlong);
            if(action>0){
                Vec mark=q.strike-flat(b.bird);
                Vec front=unit(flat(mark),b.look);
                V goal=v(dot(mark,cross(Y,front))/size,(mark.y-altitude)/size,dot(mark,front)/size);
                V shoulder=rig.pos("UpperArm_R");
                turn(rig.id.at("UpperArm_R"),shoulder,aim(shaft(gripAlong)-shoulder,goal-shoulder,action));
                V palm=shaft(gripAlong);
                turn(hand,palm,aim(rig.world[wand].r[1],goal-palm,action));
                reach((goal-shaft(1.21f))*Phoenix::ease(1-std::abs(dt)/5.f));
            }
        }
        // Roll the whole grip towards horizontal at the roof. Moving the
        // shaft up on its own leaves it visibly hanging above the hand.
        float base=s.floor?s.floor->height(flat(b.bird)):0.f;
        float h=XMVectorGetY(shaft(gripAlong))+(altitude-base-.012f)/size;
        if(h<.143f){
            reach(v(0,.143f-h,0));
            h=.143f;
        }
        if(h<1.6f){
            V axis=XMVector3Normalize(rig.world[wand].r[1]);
            float y=XMVectorGetY(axis);
            float lower=std::max((.194f-h)/(1.51f-gripAlong),(.158f-h)/(1.23f-gripAlong));
            float upper=(h-.012f)/gripAlong;
            float limit=std::clamp(y,lower,upper);
            if(std::abs(limit-y)>.00001f){
                V across=XMVectorSetY(axis,0.f);
                if(XMVectorGetX(XMVector3LengthSq(across))<.00001f)across=v(-1,0,0);
                V dir=XMVector3Normalize(across)*std::sqrt(std::max(0.f,1-limit*limit))+v(0,limit,0);
                turn(hand,shaft(gripAlong),aim(axis,dir,1));
            }
        }
    }
    for(int i=0;i<rig.N;++i){
        auto bone=XMMatrixTranspose(rig.inv[i]*rig.world[i]);
        memcpy(&s.palette[i],&bone,sizeof(SkinMatrix));
    }
    Vec sockets[3]{}, auraCenters[3]{};
    bool occluded[3]{};
    s.bossFirst=s.count;
    size_t torsoEnd=s.count;
    float bottom=1000,staffBottom=1000,torsoGap=1000;
    Vec chest{},skull{};
    float grounded=down?(mage?Phoenix::ease((t-Fight::RoofHit+3)/3.f):Phoenix::ease((t-50)/9.f)):0;
    if(!b.finalRound())grounded*=1-Phoenix::ease(mage?(t-Fight::MageRecover+44)/44.f:(t-130)/32.f);
    for(int i=0;i<count;i++){
        Vec ctr=split?b.copyPoint(i):b.bird;
        if(i && dot(ctr-b.sonic,s.camera.forward)<.7f &&
           std::abs(dot(ctr-b.sonic,s.camera.right))<10.2f){
            occluded[i]=true;continue;
        }
        Vec dir=(enter?Z:split?unit(flat(b.sonic-ctr),b.look):step==C::Staff?unit(flat(q.strike-b.bird),b.look):b.look);
        float grow=i?Phoenix::ease(wide/.65f):1;
        if(grow<.003f)continue;
        auto body=Phoenix::Frame::face(flat(ctr)+Y*altitude,dir,size*grow);
        const std::string form(1,"flpsc"[q.form]);
        auto begin=s.count;
        s.model(mage?("ny/body"+form):"dg/body",body,true);
        auto end=s.count;
        if(!i)torsoEnd=end;
        if(mage)s.model("ny/staff"+form,body,true);
        // Low hair, cuffs and fabric compress against the paving. They
        // must never jack the spine up, or lift the hammer on the far side.
        auto pad=[&](Vec x){return (s.floor?s.floor->height(x):0.f)+.009f;};
        float contact=pad(flat(ctr));
        auto socketAt=[&](const char *name){
            XMFLOAT3 vtx;XMStoreFloat3(&vtx,rig.pos(name));
            return body({vtx.x,vtx.y,vtx.z});
        };
        chest=socketAt(mage?"Spine_02":"Spine2");
        skull=socketAt("Head");
        int spine=int(rig.id.at(mage?"Spine_02":"Spine2"));
        float shift=0;
        auto settle=[&](size_t first,size_t last,bool staff){
            float low=9999;Vec foot{};
            for(size_t j=first;j<last;j++)for(auto &a:s.commands[j].vertices)
                if(a.p.y<low){low=a.p.y;foot=a.p;}
            float ground=pad(foot);
            float dy=std::max(0.f,ground-low);
            if(mage && !staff){
                // Lay the broad back and robe onto the roof, not one stray vertex.
                dy=std::lerp(dy,contact+.10f,grounded);
            }else if(staff){
                dy=shift;
            }else{
                float k=enter&&t>=34?1:0;
                dy=std::lerp(std::min(.045f,dy),ground-low,k);
                if(step==C::Charge)dy=0;
                dy=std::lerp(dy,contact-.18f,grounded);
            }
            float seen=9999;
            for(size_t j=first;j<last;j++){
                auto &part=s.commands[j];int id=0;
                for(auto &a:part.vertices){
                    float h=ground;
                    if(grounded>0 && a.p.y<1.0f)h=pad(a.p);
                    float raw=a.p.y+dy;

                    a.p.y=std::max(h,raw);
                    seen=std::min(seen,a.p.y);
                    if(!staff && grounded>.95f && a.p.y<1.6f){
                        auto &skin=part.source->vertices[id];
                        if(skin.joints[0]==spine)torsoGap=std::min(torsoGap,a.p.y-h+.009f);
                    }
                    ++id;
                }
            }
            if(!i)(staff?staffBottom:bottom)=seen;
            return dy;
        };
        shift=settle(begin,end,false);
        if(mage)settle(end,s.count,true);
        auraCenters[i]=chest+Y*shift;
        sockets[i]=socketAt(mage?"Wand":step==C::Fist?"Finger_B1_R":"Hammer_Sub")+Y*shift;
        if(mage){
            V crystal=XMVector3TransformCoord(v(0,1.21f,0),rig.world[rig.id.at("Wand")]);
            XMFLOAT3 tip;XMStoreFloat3(&tip,crystal);
            sockets[i]=body({tip.x,tip.y,tip.z})+Y*shift;
        }
    }
    // The approach lens sits between Sonic and the chest. Keep that
    // single shot clear of the hammer and the near shoulder.
    if(!mage && step==C::Finish && b.guardianAge()<0)
        for(size_t part=s.bossFirst;part<s.count;part++)s.commands[part].indices.clear();
    s.bossEnd=s.count;
    for(int i=0;i<count;i++)s.shadow(split?b.copyPoint(i):b.bird,(i?wide:1)*10.f);
    if(grounded>0){
        Vec side=cross(Y,b.look);
        s.contactShadow(chest,side*(mage?6.f:7.4f),b.look*5.6f,.86f*grounded);
        s.contactShadow(skull,side*3.7f,b.look*4.3f,.86f*grounded);
        s.contactShadow(lerp(chest,b.bird,.68f),side*5.9f,b.look*5.0f,.71f*grounded);
    }
    if(s.playerRoot.y>-10)s.shadow(b.sonic,2.4f);
    // All cells come from materials referenced by the original Sparkle banks.
    // Use the live scene depth, camera and additive pass for each particle.
    const Vec rightFX=s.camera.right, upFX=s.camera.up;
    auto cell=[&](Batch &dst,Vec center,Vec x,Vec y,int tile,int grid) {
        const float a=1.f/grid;
        // Half a texel inset for the smallest 64px cells. Keep the neighboring
        // animation frame out of the sampler at glancing angles.
        const float pad=a/96.f;
        tile=(tile%(grid*grid)+grid*grid)%(grid*grid);
        s.quad(dst,center,x,y,a*(tile%grid)+pad,a*(tile/grid)+pad,a-2*pad,a-2*pad);
    };
    if(!mage){
        // cmn_stg_torch placements, transformed with the same temple matrix as the bowls.
        static constexpr Vec braziers[]={
            {-79.7189f,-1.5707f,-48.5248f},
            {0.5972f,-1.5707f,-60.1519f},
            {87.5589f,-1.5707f,-41.1251f},
            {87.4500f,-1.3304f,40.7000f},
            {0.7908f,-1.5707f,59.8122f},
            {-142.1203f,64.4066f,62.5361f},
            {-101.2000f,64.4066f,95.1500f},
            {-54.1750f,64.4066f,112.7500f},
            {-1.3750f,64.4066f,119.0750f},
            {108.0750f,63.9485f,95.4250f},
            {148.7750f,64.4985f,54.4500f},
            {140.5250f,63.9485f,-59.6750f},
            {102.8500f,63.9485f,-90.7500f},
            {47.3000f,63.9485f,-108.6250f},
            {-48.6750f,63.9485f,-110.8250f},
            {-100.6500f,63.9485f,-93.2250f},
            {-139.9750f,63.9485f,-59.4000f},
            {-158.1250f,63.9485f,-25.0250f},
            {177.1000f,63.9485f,38.5000f},
            {175.8408f,63.9485f,-36.5731f},
            {102.3000f,20.7735f,19.5250f},
            {101.4750f,20.7735f,-17.0500f},
            {-229.0750f,80.7625f,-15.6750f},
            {-228.8806f,81.4069f,16.2543f},
            {18.1500f,-4.9773f,80.8500f},
            {49.9483f,-4.9773f,75.1407f},
            {-18.4400f,-4.9773f,80.2013f},
            {-48.7399f,-4.9773f,74.5662f},
            {-101.0383f,-4.9933f,-30.2121f},
            {-48.7080f,-5.1852f,-69.7689f},
            {-16.6408f,-5.0993f,-74.7291f},
            {49.8404f,-5.1687f,-68.1717f},
            {101.7745f,-5.1053f,-32.3826f},
            {-89.1000f,-3.0514f,39.6000f}
        };
        // One clock only. Blend adjacent source cells at 10 fps, with both
        // layers sharing the same anchored geometry and depth test.
        int stamp=b.tick;
        Vec flatRight=unit(flat(rightFX),Vec{1,0,0});
        for(int sample=0;sample<2;sample++){
            float weight=sample?stamp%6/6.f:1.f-stamp%6/6.f;
            if(weight<.001f)continue;
            auto &plume=s.sprite("duel/eff_comon_fire01",{1.5f,1.15f,.92f,.99f*weight});
            for(int j=0;j<34;++j){
                Vec torch=braziers[j];
                if(dot(torch-s.camera.eye,s.camera.forward)<-6.f)continue;
                for(int k=0;k<3;k++){
                    float h=(k==1?3.45f:2.66f)*(.95f+.052f*std::sin(j*2.f+k+stamp*.049f));
                    Vec at=torch+Y*(h+1.72f)+flatRight*((k-1)*.78f);
                    cell(plume,at,flatRight*(k==1?-2.24f:1.88f),Y*h,stamp/6+sample+5*j+k*7,4);
                }
            }
        }
        for(int j=0;j<34;++j){
            Vec pt=braziers[j]+Y*3.2f;
            if(dot(pt-s.camera.eye,s.camera.forward)<-6.f)continue;
            float u=std::fmod(.009f*stamp+.137f*j,1.f);
            Vec drift=rightFX*std::sin(5*u+j)*1.21f+Y*u*5.2f;
            s.glow(pt+drift,1.23f,{1,.64f,.21f,.85f*std::sin(Pi*u)},"duel/eff_boss_chn_firespark01",2*u+j);
        }
        for(auto p:braziers)
            if(dot(p-s.camera.eye,s.camera.forward)>0)
                s.glow(p+Y*3.6f,6.1f,{1,.34f,.11f,.40f+.06f*std::sin(.063f*stamp+p.z)},"duel/eff_common_ray00");
    }
    auto arc=[&](const char*tex,Vec pt,float r,int tile,Color color){
        cell(s.sprite(tex,color),pt,rightFX*r,upFX*r,tile,2);
    };
    auto circle=[&](const char*tex,Vec pos,float r,Color c,float angle=0.f){
        Vec x=radial(angle)*r;
        s.quad(s.sprite(tex,c),flat(pos)+Y*.111f,x,cross(Y,x));
    };
    // em_dark_common_d_aura. Follow the animated spine even while splitting,
    // airborne or dazed. Smoke and dark fire fade out with the fallen body.
    if(mage && grounded<1.f){
        for(int i=0;i<count;i++){
            float alpha=(1-grounded)*(i?wide:1.f);
            if(occluded[i] || alpha<.01f)continue;
            Vec core=auraCenters[i]+s.camera.forward*2.8f;
            for(int layer=0;layer<2;layer++){
                auto &aura=s.sprite(layer?"ny/eff_common_darkfire_pa16_00":"ny/eff_common_smoke_pa16_00",
                    layer?Color{1.32f,1.f,1.16f,.68f*alpha}:ink.alpha(.19f*alpha));
                for(int lob=0;lob<7;lob++){
                    float cycle=std::fmod(.012f*b.tick+lob*.38197f+i*.19f+layer*.37f,1.f);
                    float a=lob*2.4f+i+b.tick*.012f;
                    float w=(layer?4.9f:6.6f)*std::sin(Pi*cycle);
                    Vec at=core+radial(a)*5.7f+Y*(cycle*11.f-4.8f);
                    cell(aura,at,rightFX*w,upFX*(w*1.38f),int(16*cycle),4);
                }
            }
            s.glow(sockets[i],3.1f,ink.alpha(.45f*alpha),"duel/eff_common_ray00");
        }
    }
    // Anchor each UV frame at its actual bottom contact. The forks are in
    // the source artwork. Do not build a bolt out of Super Sonic trails.
    auto bolt=[&](const char *tex,Vec foot,float h,float w,int tile,Color color){
        Vec side=unit(cross(s.camera.forward,Y),rightFX);
        if((tile/4)%2)side=-side;
        cell(s.sprite(tex,color),foot+Y*(.5f*h),side*w,Y*(.515f*h),tile,2);
    };
    if(s.sourceEffects && mage && (step==C::Power || step==C::Heal)) {
        float u=Phoenix::sat(t/162.f);
        s.glow(auraCenters[0],13.f+u*4.f,ink.alpha(.62f*std::sin(Pi*u)),
               "source/eff_com_ray_spiral00",u*Pi*1.6f);
    }
    if(mage && ((step==C::Power || step==C::Heal) || split || enter)){
        float pulse=enter?Phoenix::ease((t-33)/61.f)*(1-Phoenix::ease((t-203)/62.f)):
            split?(step==C::Merge?wide:wide*(.55f+.21f*std::sin(t*.12f))):
            Phoenix::sat(std::sin(Pi*t/162));
        for(int i=0;i<count && pulse>.005f;++i){
            Vec center=split?b.copyPoint(i):b.bird;
            circle("duel/eff_em_mstx_spell_mark00",center,(split?9.6f:14.f)*(.67f+.33f*pulse),ink.alpha(.87f*pulse),b.tick*.013f+i);
            circle("duel/eff_com_ray_ring04",center,(split?11.f:16.f)*(.67f+.33f*pulse),ink.alpha(.78f*pulse),-b.tick*.022f);
            if(occluded[i])continue;
            s.glow(sockets[i],4.2f,ink.alpha(.97f*pulse),"duel/eff_common_ray00");
            if(q.form==1)arc("duel/eff_com_thunder_02",sockets[i],5.f,b.tick/3+i,white.alpha(.93f*pulse));
            if(q.form==0)cell(s.sprite("duel/eff_common_fire_pa16_00",white.alpha(pulse)),sockets[i]+Y*1.3f,rightFX*3.3f,upFX*4.7f,3+(b.tick/5+i)%8,4);
            if(!split){
                for(int j=0;j<13;j++){
                    float life=std::fmod(.013f*b.tick+j*.153f,1.f);
                    Vec mote=center+radial(j*2.4f+b.tick*.036f)*((1-life)*10)+Y*(life*23-10);
                    s.glow(mote,3.6f,ink.alpha(.92f*pulse*std::sin(life*Pi)),"duel/eff_com_dot_ray01",j*.43f);
                }
            }
        }
    }
    if(!mage && enter){
        int a=int(t)-112;
        if(a>=-17&&a<18){
            float flash=1-Phoenix::ease(std::abs(a)/18.f);
            if(s.sourceEffects)
                s.glow(sockets[0],8.f,{.65f,.79f,1.f,.64f*flash},"source/eff_boss_pet_start_sphere01",a*.028f);
            arc("duel/eff_boss_pet_start_thunder02",sockets[0],9.f,(a+17)/3,white.alpha(.98f*flash));
            arc("duel/eff_common_thunder_pt04_00",sockets[0],4.5f,(a+17)/2,white.alpha(.80f*flash));
            if(a>=0)bolt("duel/eff_boss_pet_start_thunder01",flat(sockets[0]),24,6.f,a/3,white.alpha(.74f*flash));
        }
    }

    if(step==C::Guarded){
        float opacity=Phoenix::ease(t/8)*(1-Phoenix::ease((t-44)/15));
        Vec center=b.bird+b.look*8.5f;
        s.glow(center,9.f,Color{.36f,.71f,1,.53f*opacity},"duel/eff_boss_afr_circle1",t*.036f);
        s.glow(center,6.f,Color{.31f,.39f,1,.42f*opacity},"duel/eff_comon_shere01");
    }
    if(step==C::Staff||b.heavy()){
        int dt=q.t-b.cityContact();
        if(step==C::Staff&&dt>24)dt=q.t-b.secondContact();
        float w=1-Phoenix::ease(std::abs(dt)/16.f);
        if(w>0){
            Vec pt=dt<0?b.sonic:q.strike;
            if(mage){
                s.glow(sockets[0],3.3f,ink.alpha(.70f*w),"duel/eff_common_ray00");
                if(q.form==1)arc("duel/eff_com_thunder_04",sockets[0],4.8f,b.tick/3,ink.alpha(w));
            }else arc(step==C::Fist?"duel/eff_comon_thunder01":"duel/eff_boss_afr_thunder",
                       sockets[0],6.7f,b.tick/3,white.alpha(w));
            if(s.sourceEffects && mage) {
                const char *belt=q.form==1?"source/eff_com_blur_belt03":
                                 q.form==0?"source/eff_com_blur_belt01":"source/eff_com_blur_belt02";
                s.weaponTrack(b.tick,3,sockets[0],1.43f,ink.alpha(.8f*w),belt);
                if(q.form==0)cell(s.sprite("duel/eff_common_fire_pa16_00",white.alpha(w)),sockets[0],
                                 rightFX*2.55f,upFX*2.55f,2+(b.tick/4)%10,4);
            }
            if(s.sourceEffects && !mage && step!=C::Fist)
                s.glow(sockets[0],4.f+3.f*w,{.59f,.74f,1.f,.72f*w},"source/eff_common_enargy1",dt*.19f);
            if(dt>=0 && (mage||q.connected))s.glow(pt,5*w,white.alpha(.97f*w),"duel/eff_common_hitshock00",.1f*dt);
        }
    }
    if(b.guardianShielded()){
        float u=.48f+.52f*Phoenix::ease(t/34.f)*Phoenix::ease((Fight::StormTicks-t)/34.f);
        circle("duel/eff_boss_col_shockwave00",b.bird,Fight::BodyGap,{.43f,.64f,1,.89f*u},.019f*t);
        for(int j=0;j<9;++j){
            float a=j*2.4f+t*.042f;
            Vec pt=b.bird+radial(a)*6.3f+Y*(6.6f*std::sin(a*1.63f)+4.3f);
            arc("duel/eff_comon_thunder02",pt,6.9f,j+b.tick/3,{.72f,.88f,1,.98f*u});
        }
        for(int j=0;j<5;++j){
            Vec pt=b.bird+radial(1.257f*j-t*.046f)*5.3f;
            arc("duel/eff_comon_electric1",pt,5.1f,j+b.tick/2,{.47f,.74f,1,.63f*u});
        }
        if(s.sourceEffects) {
            s.glow(b.bird,11.f+5.f*u,ink.alpha(.71f*u),"source/eff_common_enargy1",t*.058f);
            Vec turn=radial(t*.09f)*14.f;
            s.quad(s.sprite("source/eff_boss_chn_tornado2",ink.alpha(.55f*u)),flat(b.bird)+Y*.3f,turn,cross(Y,turn));
        }
        s.glow(b.bird,14.5f,ink.alpha(.57f*u),"duel/eff_comon_circle01");
    }
    for(const auto &m:q.marks){
        int a=b.tick-m.at;
        if(a>17)continue;
        const int seed=int(std::abs(m.p.x*15+m.p.z*9));
        if(a<0){
            float k=1-Phoenix::sat(-a/60.f);
            if(mage){
                circle("duel/eff_em_mstx_spell_mark00",m.p,m.radius*1.03f,{.31f,.62f,1,.54f+k*.4f},k*2.8f+seed);
                circle("duel/eff_com_ray_ring04",m.p,m.radius*(1.26f-.26f*k),{.65f,.76f,1,.9f});
            }else{
                circle("duel/eff_boss_afr_circle1",m.p,m.radius*1.09f,{.34f,.57f,1,.69f+.25f*k});
                circle("duel/eff_boss_afr_circle1",m.p,m.radius*(1-k),{.68f,.5f,1,.60f});
                s.glow(m.p+Y*.55f,.5f+.51f*k,{.55f,.81f,1,.75f},"duel/eff_common_dot1");
            }
        }else{
            float w=1-Phoenix::ease(a/17.f);
            int id=seed+a/3;
            if(mage){
                bolt("duel/eff_com_thunder_04",m.p,45.f,10.2f,id,{.83f,1.55f,2.25f,w});
                arc("duel/eff_com_thunder_02",m.p+Y*2.8f,m.radius,id,white.alpha(w));
            }else{
                bolt("duel/eff_comon_thunder02",m.p,47.f,12.4f,id,{1.29f,1.55f,2.1f,w});
                arc("duel/eff_comon_thunder01",m.p+Y*2.5f,m.radius*.92f,id+1,{.54f,.87f,1,.94f*w});
            }
            s.glow(m.p+Y*.83f,m.radius*1.6f,{.46f,.68f,1,.79f*w},"duel/eff_common_ray00");
            circle(mage?"duel/eff_com_ray_ring04":"duel/eff_boss_afr_circle1",m.p,m.radius*(1+a*.073f),{.68f,.84f,1,.89f*w});
        }
    }
    // em_dark_mstf_fire01. Keep the incandescent volume circular when
    // viewed head-on. Only the wake stretches along the velocity vector.
    for(int layer=0;layer<3;++layer){
        for(int j=0;j<int(q.balls.size());++j)if(auto &h=q.balls[j];h.life){
            float depth=dot(h.p-s.camera.eye,s.camera.forward);
            if(depth<=.15f)continue;
            float r=Fight::FireRadius;
            // Fade only the lens-side plume. A near miss must not fill the
            // whole camera with additive white, especially in a crossfire.
            float opacity=Phoenix::ease((depth-.15f)/(3.55f*r));
            if(!layer){
                s.glow(h.p,r*2.44f,{1,.19f,.023f,.64f*opacity},"duel/eff_common_ray01");
                continue;
            }
            if(layer==2){
                s.glow(h.p,r*1.26f,{1.38f,.96f,.41f,.89f*opacity},"duel/eff_com_flare_ray00",h.life*.052f);
                continue;
            }
            Vec flow=h.velocity-s.camera.forward*dot(h.velocity,s.camera.forward);
            float spread=Phoenix::sat(len(flow)*2.f);
            Vec aim=unit(-flow,upFX),side=unit(cross(s.camera.forward,aim),rightFX);
            int phase=j*7+(184-h.life)/4;
            auto &fire=s.sprite("duel/eff_common_fire_pa16_00",{1.22f,.72f,.43f,.58f*opacity});
            cell(fire,h.p+aim*(r*1.16f*spread),-side*(r*1.18f),aim*(r*(1.19f+.53f*spread)),7+phase%7,4);
            for(int k=0;k<3;++k){
                float rot=k*(2*Pi/3)+.049f*h.life+j;
                Vec x=rightFX*std::cos(rot)+upFX*std::sin(rot);
                Vec y=upFX*std::cos(rot)-rightFX*std::sin(rot);
                cell(fire,h.p+y*(r*.18f),x*(r*1.53f),y*(r*1.63f),2+(phase+k*3)%8,4);
            }
        }
    }
    for(auto &d:q.dust){
        int age=b.tick-d.at;
        if(age<0||age>60)continue;
        float u=age/60.f, fade=(1-u)*(1-u);
        float radius=(2+(enter?27.f:22.f)*u*(2-u))*d.power;
        auto &ring=s.batch("duel/eff_boss_chn_shockwave",Mode::Glow,{1,.78f,.52f,.57f*fade});
        s.quad(ring,d.p+Y*.12f,{radius*1.6f,0,0},Z*(radius*1.6f));
        for(int layer=0;layer<(enter?3:2);layer++){
            auto &cloud=s.batch(layer?"duel/eff_boss_chn_dust":"duel/eff_boss_chn_smoke3",Mode::Alpha,
                layer?Color{.86f,.69f,.52f,(enter?.86f:.44f)*fade}:Color{.66f,.53f,.42f,(enter?.9f:.65f)*fade});
            for(int i=0;i<34;i++){
                Vec dir=radial(i*2.4f+layer*.12f);
                float l=Phoenix::sat(u*1.18f-(i%6)*.013f);
                float r=(enter?1.40f:1.f)*(1.76f+std::sqrt(l)*(3.7f+.68f*(i%4)))*d.power;
                Vec point=d.p+dir*(radius*(.41f+.091f*(i%7))*(layer==2?.63f:1.f))+Y*((.38f+l*(4+i%9)*(layer==2?1.9f:1.f))*d.power);
                s.quad(cloud,point,s.camera.right*(1.43f*r),s.camera.up*r);
            }
        }
    }
    // The impact has its own ring. Do not play a second, stationary hurt burst.
    s.effects(b);
    // Curl around the outer silhouette. Keep the particle field in the
    // character's volume, with the dense core behind the face and elbows.
    auto closeAura=[&](float opacity,float scale, float portrait=0.f){
        float tm=b.tick*.029f;
        // Stagger small curls from the tail of the fire atlas. Tint the
        // pale, dissipating cells and let each one spread and lift, keeping
        // the light behind the eyes.
        for(int pass=0;pass<2;pass++){
            auto &curl=s.sprite(pass?"duel/eff_common_fire_pa16_00":"duel/eff_boss_chn_smoke3",
                        pass?Color{1.14f,1.32f,1.29f,.48f*opacity}:Color{1.21f,1.16f,.74f,.52f*opacity});
            for(int j=0;j<27;j++){
                float life=std::fmod(.6180339f*j+tm*(.81f+.091f*(j%3)),1.f);
                float sign=j%2?1.f:-1.f;
                float turn=j*2.39996f+life*4.3f;
                float curlX=.245f+.11f*life+.13f*std::sin(turn)+.068f*std::sin(j*.8f+turn*1.7f);
                float height=life*1.56f-.65f+.19f*std::cos(turn)+.42f*portrait*(life-.6f);
                float trail=.015f;
                Vec pt=b.sonic+Y*(height*scale)+rightFX*((sign*curlX-trail)*scale)
                     +s.camera.forward*(.21f+.12f*std::cos(turn));
                float angle=turn*.46f;
                Vec axis=rightFX*std::cos(angle)+upFX*std::sin(angle);
                Vec lift=upFX*std::cos(angle)-rightFX*std::sin(angle);
                float size=scale*(.16f+.17f*life)*std::sin(Pi*life);
                if(pass)cell(curl,pt,axis*size,lift*(size*.73f),8+int(6.99f*life),4);
                else s.quad(curl,pt,axis*size,lift*(size*.79f));
            }
        }
        if(portrait>0){
            // Wrap short curls through the depth of the shot. The far
            // half goes behind the quills and arms, the other half turns
            // across the boots. Leave a clear window over the eyes.
            auto &veil=s.sprite("duel/eff_boss_chn_smoke3",
                                  {1.1f,1.19f,1.14f,(.41f+.24f*portrait)*opacity});
            for(int j=0;j<45;++j){
                float u=std::fmod(.7548777f*j+tm*(.62f+.053f*(j%4)),1.f);
                float phase=tm*.67f+j*2.4f+u*5.2f;
                float r=(.34f+.14f*std::sin(phase*2.4f+.8f*j)+.11f*u)*scale;
                float z=std::sin(phase);
                float v=1.90f*u-.90f+.094f*std::sin(phase*3.f);
                Vec center=b.sonic+rightFX*(r*std::cos(phase))+s.camera.forward*(r*z)
                          +Y*(v*scale);
                float width=(.129f+.087f*std::cos(j*2.33f))*scale*std::sin(Pi*u);
                float tilt=1.10f*z;
                Vec x=rightFX*std::cos(tilt)-upFX*std::sin(tilt);
                Vec y=rightFX*std::sin(tilt)+upFX*std::cos(tilt);
                s.quad(veil,center,x*width,y*(width*2.13f));
                if(portrait>.95f && z<0 && v<.17f){
                    // Sweep the lower return of the curl across the boot
                    // and forearm. Keep the eyelid silhouette unobstructed.
                    Vec end=center-s.camera.forward*(.16f*scale)-upFX*(.087f*scale);
                    s.quad(veil,end,y*(width*.87f),x*(width*1.58f));
                }
            }
        }
        for(int pass=0;pass<2;pass++){
            // One soft glint per mote. The brazier sheet contains an entire
            // cloud of red embers and resolves into separate clusters here.
            auto &mesh=s.batch(pass?"duel/eff_common_ray00":"duel/eff_boss_chn_smoke3",
                         Mode::Glow,pass?Color{1.58f,1.47f-1.09f*portrait,.81f-.51f*portrait,.73f*opacity}:Color{1.25f,1.17f,.78f+.24f*portrait,.26f*opacity});
            for(int j=0;j<(pass?58:42);++j){
                float u=std::fmod(.382f*j+tm*(pass?.55f:.38f)+pass*.13f,1.f);
                float angle=j*1.97f+.65f*std::sin(8*u+j)+tm;
                float r=(.37f+.113f*std::sin(tm*1.21f+j)+.21f*u+pass*.25f)*scale;
                // The reverse close-up includes the crossed gloves, quills
                // and knees. Carry the sparks along the full contour.
                float wrap=portrait*std::sin(Pi*u);
                r*=1+wrap*(pass?.15f:.06f);
                Vec pt=b.sonic+Y*((1.65f*u-.64f+.33f*portrait*(u-.54f))*scale)+rightFX*(std::cos(angle)*r)
                        +s.camera.forward*(.23f+.21f*std::sin(angle));
                float dim=std::sin(Pi*u);
                float size=(pass?.007f+.0032f*(j%4)+.006f*portrait:.14f+.20f*u)*scale*dim;
                float phi=angle+u*5,cs=std::cos(phi),sn=std::sin(phi);
                Vec across=(rightFX*cs+upFX*sn)*size,up=(upFX*cs-rightFX*sn)*(size*(pass?1.f:2.45f));
                s.quad(mesh,pt,across,up);
            }
        }
    };
    if(enter)s.title(b.nameFrame(),g_viewport.width/g_viewport.height,b.trial,true);
    if(step==C::Finish || down){
        // These are depth-tested strips in the native particle pass. They share
        // the solid core and feathered tail from the flight and impact materials.
        float a=down?b.lastImpact()+t:t;
        Vec root=flat(b.bird),side=cross(Y,b.axis);
        auto edge=[&](Batch &mesh,Vec from,Vec to,float r0,float r1){
            Vec crossAxis=unit(cross(to-from,s.camera.forward),rightFX);
            uint16_t n=uint16_t(mesh.vertices.size());
            for(Vec x:{from+crossAxis*r0,to+crossAxis*r1,to-crossAxis*r1,from-crossAxis*r0})
                mesh.vertices.push_back({x,.5f,.5f});
            for(int j:{0,1,2,0,2,3})mesh.indices.push_back(uint16_t(n+j));
        };
        if(mage && a<Fight::SlamHit+Fight::RoofHit+21){
            constexpr float launch=Fight::LiftHit, slam=Fight::SlamHit, land=slam+Fight::RoofHit;
            float dropping=Fight::slamDrop(a-slam);
            // The trapping pulses travel over the live robe. Keep each
            // ember attached to its launch vertex until it shears away.
            auto pulse=[&](float on,float crest,float hold,float off){
                return Phoenix::ease((a-on)/(crest-on))*(1-Phoenix::ease((a-hold)/(off-hold)));
            };
            float surge=std::max(pulse(Fight::LowEnd-5,Fight::LowEnd,launch,launch+6),
                                 pulse(Fight::HighEnd-6,Fight::HighEnd,slam-3,slam+3));
            float glow=.27f*std::max(pulse(launch,launch+5,launch+10,launch+19),pulse(slam,slam+4,slam+9,slam+14));
            float burn=std::max(surge,glow);
            if(burn>.001f){
                // Warm the surface under the streaks. The lateral falls
                // in intensity come from the active material's own maps.
                auto &flecks=s.batch("duel/eff_common_dot1",Mode::Glow,{1.42f,.056f,.12f,.92f*burn});
                int count=0;
                for(size_t j=s.bossFirst;j<torsoEnd;++j){
                    auto &body=s.commands[j];
                    body.tint.r*=1+1.67f*burn;
                    body.tint.g*=1-.83f*burn;
                    body.tint.b*=1-.74f*burn;
                    const auto &vertices=body.vertices;
                    for(size_t n=0;n<vertices.size()&&count<620;n+=13){
                        const Vec pos=vertices[n].p;
                        Vec d=pos-chest;
                        Vec normal=unit(d,Y);
                        float seed=(n*91+97*j)%131*.007633588f;
                        float v=std::fmod(seed+.039f*(a+17.f),1.f);
                        float radius=(.055f+.17f*seed)*(.5f+.5f*surge);
                        float light=std::sin(Pi*v);
                        Vec at=pos+normal*(.055f+.74f*v*v)+Y*(v*v*(.27f+seed*.73f))-
                               s.camera.forward*.035f;
                        s.quad(flecks,at,rightFX*(radius*light),upFX*(radius*light));
                        ++count;
                    }
                }
            }
            // Cyan cloth reflects little red incident light. Bind a second,
            // grazing pulse to the same deformed surface during the two
            // captures. Depth still comes from the skin, including the folds.
            if(burn>.015f){
                for(size_t j=s.bossFirst;j<torsoEnd;++j){
                    if(s.commands[j].mode!=Mode::Solid)continue;
                    auto &layer=s.batch("eff_com_flash00",Mode::Alpha,
                                       {.205f,.003f,.011f,.69f*burn});
                    const auto &part=s.commands[j];
                    layer.indices.assign(part.indices.begin(),part.indices.end());
                    layer.vertices.reserve(part.vertices.size());
                    for(auto &v:part.vertices){
                        float angle=std::abs(dot(v.normal,s.camera.forward));
                        float front=dot(v.p-chest,b.axis);
                        float phase=(v.p.y-chest.y)*.75f+front*.69f-.21f*a;
                        float u=.5f+.26f*angle+.109f*std::sin(phase);
                        layer.vertices.push_back({v.p-s.camera.forward*.006f,u,.5f});
                    }
                }
            }
            // Use the same trajectory for the actor and the leading edge. No
            // phantom closing segment exists before Sonic completes the circle.
            for(int loop=0;loop<2;++loop){
                bool high=loop!=0;
                float begin=float(Fight::loopStart(high)), end=float(Fight::loopEnd(high));
                float coverage=Phoenix::sat((a-begin)/(end-begin));
                float hit=high?slam:launch;
                float fade=1-Phoenix::ease((a-hit-6)/(high?float(Fight::RoofHit-5):18.f));
                if(coverage<=0||fade<=0)continue;
                float pressure=Phoenix::ease((a-end+4)/7);
                float ripple=Phoenix::ease((a-hit)/17);
                float flare=pulse(end-3,end+1,end+3,end+10);
                float stretch=high?(-24.f*dropping):b.spearLift()*.71f;
                // Sample the flight path itself up to the player's current
                // position. Only close the strip when the loop has closed.
                const bool closed=coverage>=1.f;
                constexpr int last=104;
                std::array<Vec,last+1> path;
                for(int i=0;i<=last;++i)path[i]=b.ringAt(begin+(end-begin)*(coverage*i/last),high);
                for(int layer=0;layer<3;++layer){
                    Color hue=layer==0?Color{1.05f,.77f,.13f,.43f*fade}:layer==1?Color{.98f,.73f,.18f,.9f*fade}:Color{.99f,.94f,.71f,fade};
                    hue.b+=flare*.45f;
                    auto &strip=layer?s.batch("eff_com_flash00",Mode::Alpha,hue):s.sprite("eff_spsonic_tail",hue);
                    for(int strand=-1;strand<=1;++strand){
                        float thick=(layer==0?.88f:layer==1?.31f:.145f)*(strand?.45f:1.f);
                        thick*=1+.46f*pressure+.33f*flare;
                        auto first=uint16_t(strip.vertices.size());
                        for(int i=0;i<=(closed?last-1:last);++i){
                            Vec center=path[i],rim=unit(flat(center-root),b.axis);
                            float wobble=std::sin(4*Pi*(coverage*i/last)+strand*1.7f+.072f*a);
                            Vec pt=center+Y*(stretch+strand*(.38f+.16f*wobble+pressure*.83f)
                                    +ripple*(1.5f+1.6f*strand+2.7f*dot(rim,side)))
                                    +rim*(ripple*(6.5f+2.6f*strand)+strand*(.24f+.63f*pressure));
                            Vec prev=path[i?i-1:(closed?last-1:0)],next=path[i<last?i+1:last];
                            Vec rel=pt-s.camera.eye;
                            Vec across=unit(cross(next-prev,unit(rel,s.camera.forward)),upFX);
                            float z=dot(rel,s.camera.forward);
                            float nearFade=Phoenix::sat((z-6.f)/24.f);
                            Vec offset=across*(thick*(.42f+.58f*nearFade));
                            strip.vertices.push_back({pt+offset,.5f,0.f});
                            strip.vertices.push_back({pt-offset,.5f,1.f});
                        }
                        for(int i=0;i<last;++i){
                            int k=first+i*2,next=closed&&i==last-1?first:k+2;
                            for(int n:{k,next,next+1,k,next+1,k+1})strip.indices.push_back(uint16_t(n));
                        }
                    }
                }
            }
            // Keep a short wake attached as the low loop feeds the high one.
            // Only the trailing arc is retained once Sonic leaves each ring.
            if(!down && a>1){
                float strength=1-Phoenix::ease((a-Fight::HighEnd)/15);
                Vec tail=b.sonic;
                for(int j=1;j<=12 && j<=a;++j){
                    Vec pt=b.loopFlight(a-float(j));
                    float v=1-j/13.f;
                    s.streak(tail,pt,.55f*v,{1.2f,.68f,.10f,.65f*v*strength});
                    tail=pt;
                }
            }
            // Intersect the live deformed body only. The wand and particle
            // cards are independent draws and must never catch a lance.
            auto span=[&](Vec at,Vec ray,float &first,float &last){
                first=1e4f;last=-1e4f;
                for(size_t part=s.bossFirst;part<torsoEnd;++part){
                    const auto &mesh=s.commands[part];
                    for(size_t k=0;k+2<mesh.indices.size();k+=3){
                        const Vec a0=mesh.vertices[mesh.indices[k]].p;
                        Vec u=mesh.vertices[mesh.indices[k+1]].p-a0;
                        Vec v=mesh.vertices[mesh.indices[k+2]].p-a0;
                        Vec crossV=cross(ray,v);
                        float det=dot(u,crossV);
                        if(std::abs(det)<1.e-6f)continue;
                        Vec diff=at-a0;
                        float x=dot(diff,crossV)/det;
                        if(x<0 || x>1)continue;
                        Vec crossU=cross(diff,u);
                        float y=dot(ray,crossU)/det;
                        if(y<0 || x+y>1)continue;
                        float along=dot(v,crossU)/det;
                        if(std::abs(along)>13.5f)continue;
                        first=std::min(first,along);last=std::max(last,along);
                    }
                }
                return last-first>.28f;
            };
            for(int strike=0;strike<2;++strike){
                if(a<(strike?Fight::HighEnd:Fight::LowEnd))continue;
                float fade=strike?1-Phoenix::ease((a-land-3)/16):1-Phoenix::ease((a-Fight::HighStart+3)/20);
                if(fade<=0)continue;
                Vec lead=unit(flat(b.look),b.axis),across=cross(Y,lead);
                float left,right;
                Vec core=chest;
                if(span(chest,lead,left,right))
                    core+=lead*std::clamp(.5f*(left+right),-1.85f,1.85f);
                int count=strike?1:4;
                for(int j=0;j<count;++j){
                    float angle=.38f+2.094395f*j;
                    Vec spoke=across*std::cos(angle)+lead*std::sin(angle);
                    // Keep the main shaft on the spine. The others enter at
                    // separate inclinations and pass through, not around, it.
                    constexpr float slopes[]={.04f,.39f,.52f,.31f};
                    Vec direction=strike?-Y:unit(Y+spoke*slopes[j]);
                    Vec at=core+(j?spoke*1.17f:Vec{});
                    float entry,exit;
                    bool inside=span(at,direction,entry,exit);
                    if(!inside&&j){at=core+spoke*.43f;inside=span(at,direction,entry,exit);}
                    if(!inside){at=chest;inside=span(at,direction,entry,exit);}
                    if(!inside){entry=-1.4f;exit=1.4f;}
                    float liftFlash=pulse(launch,launch+6,launch+11,launch+22);
                    float radius=strike?(1.08f+.43f*Phoenix::ease((a-slam+3)/6)-.57f*Phoenix::ease((a-slam-17)/19))
                                       :(j?.41f:.69f)*(1+.63f*liftFlash);
                    float start=(strike?96.f-at.y:.13f-at.y)/direction.y;
                    // Drive the point through the robe first, then carry
                    // both down the same trajectory. Anchor to the paving
                    // only once the caster has actually reached the roof.
                    float end=std::max(exit+8.f,15.5f-j*.6f);
                    if(strike){
                        float drive=std::lerp(12.1f,2.45f,dropping);
                        end=a>=land ? at.y+.22f : std::min(at.y-.06f,std::max(exit+.16f,drive));
                    }
                    float hit=strike?slam-2.f:launch-2.f+j*1.38f;
                    float approach=Phoenix::sat((a-(strike?Fight::HighEnd:Fight::LowEnd))/(hit-(strike?Fight::HighEnd:Fight::LowEnd)));
                    float beyond=Phoenix::sat((a-hit)/(strike?4.f:12.f));
                    // Hold a distinct leading point above the second loop,
                    // then drive it down through the moving torso.
                    float from=strike?std::min(start+8.f,entry-22.f):start;
                    float tipAt=std::lerp(from,entry,strike?(approach*(.74f+.26f*approach)):approach);
                    if(a>=hit)tipAt=std::lerp(entry,end,beyond*(1.7f-.70f*beyond));
                    if(tipAt<=start+.04f)continue;
                    Vec tip=at+direction*tipAt;
                    Vec butt=at+direction*start;

                    float headLen=std::min(tipAt-start,radius*(strike?4.1f:7.2f));
                    Vec collar=tip-direction*headLen;
                    float widthGrow=std::min(1.f,(tipAt-start)/std::max(.001f,headLen*1.15f));

                    for(int layer=0;layer<2;++layer){
                        auto &shaft=s.batch("eff_com_flash00",Mode::Alpha,layer?Color{.84f,.81f,.72f,fade}:Color{.92f,.69f,.19f,fade});
                        float w=radius*widthGrow*(layer?.59f:1.f);
                        float thin=strike?1.f:.72f+.57f*liftFlash;
                        edge(shaft,butt,collar,w*.64f*thin,w*.86f*thin);
                        edge(shaft,collar,tip,w*2.06f,0);
                        edge(shaft,collar-direction*.16f,collar+direction*.13f,w*3.2f,w*3.2f);
                        Vec blade=unit(cross(direction,s.camera.forward),rightFX);
                        for(float sign:{-1.f,1.f})
                            edge(shaft,collar+blade*(sign*w*2.06f),collar-direction*(w*2.2f),w*.04f,w*.58f);
                    }
                    s.streak(butt,tip,radius*(strike?4.7f:3.80f),{.92f,.78f,.36f,(strike?.26f:.19f)*fade});
                    if(!strike){
                        auto &spark=s.sprite("eff_com_flash00",{1.36f,1.21f,.59f,.78f*fade});
                        Vec blade=unit(cross(direction,s.camera.forward),rightFX);
                        for(int n=0;n<14;n++){
                            float u=std::fmod(n*.617f+j*.213f+a*.031f,1.f);
                            Vec pt=lerp(butt,tip,u)+blade*(radius*(1.4f+2.3f*u)*std::cos(24.9f*u+n+j));
                            edge(spark,pt,pt+direction*(.2f+.76f*u),.055f,.006f);
                        }
                    }
                    if(strike && a>slam+3 && a<land){
                        // The flare burns away to reveal the spear behind it.
                        // Draw the core at the same depth as the moving shaft,
                        // so the robe occludes it between entry and exit.
                        float dim=pulse(slam+1,slam+5,land-5,land);
                        Vec transverse=unit(cross(direction,s.camera.forward),rightFX);
                        if(dot(transverse,rightFX)<0)transverse=transverse*(-1.f);
                        float w=radius*(1.06f+.19f*Phoenix::ease((a-slam-17)/8));
                        auto &metal=s.batch("eff_com_flash00",Mode::Alpha,{.97f,.53f,.085f,.61f*dim});
                        edge(metal,butt,collar,w*.73f,w);
                        edge(metal,collar,tip,w*1.92f,.012f);
                        float sideFlash=pulse(slam+2,slam+4,slam+5,slam+7)+pulse(slam+7,slam+9,land-3,land);
                        auto &shine=s.sprite("eff_com_flash00",{1.66f,1.39f,.54f,.95f*dim*(1-sideFlash)});
                        edge(shine,butt+transverse*(w*.66f),collar+transverse*(w*.92f),w*.14f,w*.19f);
                        edge(shine,collar+transverse*(w*1.78f),tip,w*.21f,.014f);
                        float glint=.53f+1.05f*pulse(slam+5,slam+7,slam+9,slam+11);
                        s.streak(butt+transverse*w,collar+transverse*w,w*1.38f,{1.24f,.8f,.25f,glint*dim*fade*(1-sideFlash)});
                    }
                    s.glow(collar,radius*4.35f,{1.3f,.81f,.17f,.70f*fade},"duel/eff_common_ray01");
                    // Short contact flares at the real entry and exit surfaces.
                    for(float contact:{entry,exit}){
                        if(!inside||tipAt<contact)continue;
                        Vec pt=at+direction*contact;
                        float flash=1-Phoenix::ease((tipAt-contact)/9.f);
                        s.glow(pt,radius*2.7f+flash*1.1f,{1.35f,.75f,.14f,fade*(.37f+.59f*flash)},"duel/eff_common_ray01");
                    }
                }
            }
            float rise=pulse(launch-1,launch+8,launch+17,Fight::HighStart+4);
            if(rise>0){
                auto &rays=s.sprite("eff_com_flash00",{1.42f,1.16f,.42f,.59f*rise});
                for(int j=0;j<67;++j){
                    float v=std::fmod(j*.736f+(a-launch+1)*.035f,1.f);
                    Vec o=root+radial(j*2.4f+a*.025f)*(8.f+6.25f*v)+Y*(5+b.spearLift()*.48f+22.f*v);
                    edge(rays,o,o+Y*(.38f+.98f*v),.060f,.01f);
                }
            }
            float sparks=pulse(slam-14,slam-5,slam+5,slam+20);
            if(sparks>0)for(int j=0;j<74;++j){
                float life=std::fmod((a-slam+15)*.039f+j*.75487766f,1.f);
                Vec drift=radial(j*1.78f+a*.016f)*(7.7f-3.53f*life);
                Vec pt=root+Y*(32+life*21-24.f*dropping)+drift;
                s.glow(pt,.31f+.6f*life,{1.55f,1.29f,.65f,.85f*sparks*std::sin(life*Pi)},"duel/eff_com_dot_ray01");
            }
            // Keep the impact local to the chest so the falling point
            // and the end of the second circle are visible together.
            float flare=pulse(launch-1,launch+1,launch+3,launch+9)+pulse(slam-2,slam,slam+2,slam+7);
            if(flare>0)s.glow(chest,15.f,{1.25f,.84f,.24f,.92f*flare},"duel/eff_common_ray01");
            if(a>=land){
                float pulse=1-Phoenix::ease((a-land)/18.f);
                s.glow(root+Y*.63f,19.f,{1.35f,.71f,.16f,.67f*pulse},"duel/eff_common_ray01");
            }
        }
        if(!mage){
            const int age=b.guardianAge();
            if(age<0){
                closeAura(.72f,1.08f);
                // Each departing silhouette tears into a few parallel lines.
                // The live model owns the depth in front of every ribbon.
                for(int k=1;k<=Fight::GuardianChanges;++k){
                    const int leave=Fight::GuardianRun[k].tick-3;
                    const float elapsed=t-leave;
                    if(elapsed<=0 || elapsed>=10)continue;
                    const float fade=1-Phoenix::ease((elapsed-1)/9.f);
                    const Vec start=b.impactPath(float(leave))+Y*.45f;
                    const Vec end=b.impactPath(std::min(t,float(leave+3)))+Y*.45f;
                    const Vec screenDir=unit((end-start)-s.camera.forward*dot(end-start,s.camera.forward),rightFX);
                    const Vec across=unit(cross(screenDir,s.camera.forward),upFX);
                    const Vec travel=end-start;
                    s.streak(start,end,.32f,{1.34f,.70f,.09f,.53f*fade});
                    auto &rays=s.sprite("eff_com_flash00",{1.64f,1.23f,.47f,.78f*fade});
                    for(int n=0;n<19;++n){
                        const float r=std::fmod((k*7+n*13)*.7548777f,1.f);
                        const float offset=(n-9)*.079f;
                        const float from=std::fmod((k*9+n*17)*.618034f,1.f)*.34f;
                        const float reach=std::fmod((n*n+11*k)*.41421356f,1.f);
                        const float tip=std::min(1.f,from+.19f+.39f*r+.31f*reach);
                        Vec line=start+across*offset;
                        edge(rays,line+travel*from,line+travel*tip,(.006f+.021f*r)*fade,.001f);
                    }
                }
                // Short converging glints in the last push leave the face clear.
                float drive=Phoenix::ease((t-26.f)/11.f);
                if(drive>0){
                    auto &speed=s.sprite("eff_com_flash00",{1.42f,.95f,.32f,.61f*drive});
                    for(int j=0;j<54;++j){
                        const float angle=j*2.39996f;
                        const float u=std::fmod(j*.618034f+t*.154f,1.f);
                        Vec dir=rightFX*std::cos(angle)+upFX*std::sin(angle);
                        Vec middle=s.camera.eye+s.camera.forward*3.f;
                        float dist=1.03f+1.78f*u;
                        edge(speed,middle+dir*dist,middle+dir*(dist+.34f+.24f*(j%4)),.0007f,.004f+.003f*(j%3));
                    }
                }
            }
            if(age>=0 && age<Fight::GuardianReveal){
                Vec mid=s.camera.eye+s.camera.forward;
                float size=std::tan(s.camera.fov*Pi/360);
                Vec x=rightFX*size,y=upFX*size;
                // Sample the two-frame holds in the counter. The only inputs
                // are the line angle, offset in half-heights and taper size.
                struct Slash { float angle,offset,r; };
                struct Beat { int start,count; Slash line[4]; };
                static constexpr Beat timing[]={
                    {0,1,{{2.89725f,0.14815f,0.07831f}}},
                    {2,2,{{2.89725f,0.14815f,0.11852f},{2.54818f,-0.53704f,0.06722f}}},
                    {4,3,{{2.89725f,0.12963f,0.11852f},{2.58309f,-0.53704f,0.11714f},{2.82743f,-0.16667f,0.05904f}}},
                    {6,4,{{2.86234f,-0.16667f,0.11852f},{2.47837f,-0.46296f,0.08277f},{2.82743f,0.11111f,0.04537f},{1.30900f,-1.27778f,0.05394f}}},
                    {8,4,{{2.87979f,-0.16667f,0.11473f},{1.32645f,-1.22222f,0.11764f},{0.76794f,0.94444f,0.06477f},{2.84489f,0.09259f,0.04537f}}},
                    {10,4,{{0.17453f,-0.20370f,0.08786f},{0.69813f,0.87037f,0.11852f},{1.32645f,-1.22222f,0.11852f},{0.19199f,-0.03704f,0.04537f}}},
                    {12,4,{{0.20944f,-0.14815f,0.11852f},{0.71558f,0.88889f,0.11495f},{2.18166f,0.16667f,0.06561f},{0.20944f,-0.38889f,0.04537f}}},
                    {14,3,{{0.20944f,-0.14815f,0.11852f},{2.25147f,0.12963f,0.11226f},{2.58309f,-1.12963f,0.07492f}}},
                    {15,4,{{2.23402f,0.14815f,0.11852f},{2.35619f,-1.16667f,0.11852f},{0.38397f,-0.87037f,0.06973f},{0.19199f,-0.14815f,0.04537f}}},
                    {17,4,{{0.40143f,-0.85185f,0.11852f},{2.49582f,-1.09259f,0.11852f},{1.23918f,1.29630f,0.08754f},{1.22173f,1.11111f,0.04537f}}},
                    {19,3,{{1.15192f,1.16667f,0.11852f},{0.40143f,-0.85185f,0.11257f},{2.26893f,0.00000f,0.05906f}}},
                    {21,4,{{2.28638f,-0.01852f,0.11852f},{1.25664f,1.27778f,0.11852f},{0.59341f,-0.27778f,0.05948f},{0.59341f,-0.12963f,0.04537f}}},
                    {23,4,{{0.57596f,-0.20370f,0.11852f},{2.28638f,-0.03704f,0.10887f},{0.57596f,-0.42593f,0.04537f},{1.97222f,1.18519f,0.07157f}}},
                    {25,4,{{0.54105f,-0.24074f,0.11852f},{2.89725f,0.12963f,0.08207f},{2.02458f,1.05556f,0.09156f},{0.54105f,-0.46296f,0.04537f}}},
                    {27,4,{{2.89725f,0.14815f,0.11852f},{2.00713f,1.11111f,0.10654f},{2.40855f,-0.48148f,0.05963f},{0.59341f,-0.29630f,0.04537f}}},
                    {29,4,{{2.89725f,0.14815f,0.11852f},{2.39110f,-0.46296f,0.09964f},{0.20944f,0.11111f,0.04629f},{0.29671f,-0.40741f,0.04537f}}},
                    {31,4,{{0.20944f,0.09259f,0.11020f},{2.40855f,-0.46296f,0.11650f},{0.69813f,0.92593f,0.05868f},{0.13963f,-0.55556f,0.04537f}}},
                    {33,4,{{0.19199f,0.11111f,0.10075f},{0.64577f,0.88889f,0.10941f},{1.32645f,-1.22222f,0.08025f},{2.42601f,-0.46296f,0.04537f}}},
                    {35,4,{{0.17453f,-0.20370f,0.09231f},{0.71558f,0.88889f,0.11852f},{1.32645f,-1.22222f,0.11852f},{0.17453f,-0.01852f,0.04537f}}},
                    {37,3,{{0.19199f,-0.16667f,0.11852f},{1.32645f,-1.22222f,0.11407f},{2.26893f,0.11111f,0.07803f}}},
                    {39,4,{{0.20944f,-0.14815f,0.11852f},{2.30383f,0.09259f,0.11062f},{2.44346f,-0.75926f,0.07370f},{1.32645f,-1.22222f,0.04672f}}},
                    {41,3,{{2.32129f,0.07407f,0.11852f},{2.44346f,-0.70370f,0.11852f},{0.41888f,-0.90741f,0.04647f}}},
                    {43,3,{{2.44346f,-0.72222f,0.11852f},{0.40143f,-0.85185f,0.09473f},{1.08210f,0.50000f,0.08703f}}},
                    {45,3,{{1.04720f,0.46296f,0.11852f},{0.40143f,-0.85185f,0.11852f},{2.30383f,0.01852f,0.04537f}}},
                    {47,3,{{2.28638f,0.00000f,0.11852f},{1.04720f,0.46296f,0.10945f},{0.05236f,-0.48148f,0.04537f}}},
                };
                const Beat *pulse=timing;
                for(auto &k:timing)if(age>=k.start)pulse=&k;
                // Alpha on this atlas cell uses the radial falloff from
                // the native shadow material. A strip samples the full
                // diameter. Vary V as well for feathered spark endpoints.
                auto ray=[&](Batch &mesh,Vec from,Vec to,float w0,float w1,float softness,bool ends=false){
                    Vec axis=unit(cross(to-from,s.camera.forward),rightFX);
                    const uint16_t first=uint16_t(mesh.vertices.size());
                    const float u0=.5f-softness,u1=.5f+softness;
                    float v0=ends?0.f:.5f,v1=ends?1.f:.5f;
                    mesh.vertices.insert(mesh.vertices.end(),{
                        {from+axis*w0,u0,v0},{to+axis*w1,u0,v1},
                        {to-axis*w1,u1,v1},{from-axis*w0,u1,v0}});
                    for(int k:{0,1,2,0,2,3})mesh.indices.push_back(uint16_t(first+k));
                };
                float fade=1-Phoenix::ease((age-55.f)/4.f);
                s.quad(s.batch("eff_com_flash00",Mode::Alpha,{.013f,.010f,.014f,fade}),mid,x*4.2f,y*2.2f,.5f,.5f,0,0);
                // The swipes hit in pairs of pictures. The outgoing tip is
                // red, the core heats over the next exposure and the residual
                // trail fades to ochre. Keep those states with the stroke
                // even when its brightness order in the exposure changes.
                static constexpr int incoming[]={0,1,2,3,2,0,2,2,2,2,2,2,3,1,2,2,2,2,0,2,2,2,2,2,-1};
                const int fresh=incoming[pulse-timing];
                // Sparks carry the direction of the contact. Use separate
                // ejection points and flight lengths instead of expanding
                // every particle on one radius around the contact.
                struct Strike {int start;float px,py,heading;};
                static constexpr Strike hits[]={
                    {2,-.04f,.03f,.44f},{6,1.65f,-.69f,2.03f},
                    {12,-.43f,.32f,-1.94f},{17,1.04f,.20f,-.39f},
                    {21,1.23f,-.73f,1.92f},{25,-1.02f,-.91f,.66f},
                    {27,1.29f,-.34f,2.41f},{29,.00f,1.03f,-1.47f},
                    {33,1.64f,-.07f,2.87f},{37,1.13f,-.53f,-.71f},
                    {41,-1.51f,-.91f,.53f},{45,-.40f,.45f,-.47f}
                };
                const float sample=age<49?float(pulse->start):float(age|1);
                if(age>=2 && age<59){
                    for(int layer=0;layer<5;++layer){
                        Color tint=layer==4?Color{.86f,.81f,.69f,.59f}:layer==0?Color{.86f,.40f,.16f,.34f}:layer==1?Color{.89f,.59f,.25f,.49f}:
                                   layer==2?Color{.83f,.79f,.69f,.57f}:Color{.94f,.93f,.85f,1.f};
                        auto &fan=s.batch("eff_com_flash00",Mode::Alpha,tint);
                        for(auto &hit:hits){
                            float t=(sample-hit.start)/11.f;
                            if(t<0||t>=1)continue;
                            Vec point=mid+x*hit.px+y*hit.py;
                            for(int n=0;n<(layer<2?46:layer==2?30:layer==4?63:21);++n){
                                float phase=n*14.621f+hit.start*4.31f;
                                Vec center=point+(x*std::sin(phase*3.687f)+y*std::cos(phase*1.176f))*(.048f+.09f*t);
                                float h=.5f+.5f*std::sin(phase);
                                float beta=n*2.39996f+.19f*std::cos(phase);
                                float k=hit.heading+beta-.41f*std::sin(beta)+.087f*std::sin(n*1.452f+layer*2.28f);
                                Vec direction=x*std::cos(k)+y*std::sin(k);
                                float travel=.33f+.98f*std::sqrt(t+.032f);
                                float l=travel*(.42f+.91f*h+.19f*std::cos(beta));
                                float rear=l*(.11f+.17f*h+t*.19f);
                                float w=size*(1-.71f*t)*(.48f+.78f*h);
                                if(layer==4){
                                    Vec start=center+direction*(rear+.08f*std::cos(phase));
                                    ray(fan,start,center+direction*l,w*.026f,w*.008f,.50f,true);
                                }else if(layer==3){
                                    float d=l+.44f*(t+.19f)+.21f*std::cos(3.1f*phase);
                                    ray(fan,center+direction*d,center+direction*(d+.16f+.18f*h),w*.034f,w*.005f,.5f,true);
                                }else{
                                    float width=w*(layer==0?.25f:layer==1?.166f:.085f);
                                    float f=layer==2?.92f:layer==0?1.23f:1.f;
                                    ray(fan,center+direction*rear,center+direction*(l*f),width*.61f,width,.50f,true);
                                }
                            }
                        }
                    }
                }
                if(age<49){
                    for(int layer=0;layer<6;++layer){
                        Color tint=layer==0?Color{.51f,.49f,.14f,.49f}:layer==1?Color{.91f,.085f,.063f,.82f}:
                                   layer==2?Color{.85f,.71f,.49f,.48f}:layer==3?Color{.87f,.82f,.73f,.83f}:
                                   layer==4?Color{.809f,.805f,.78f,1.f}:Color{.797f,.78f,.72f,.75f};
                        auto &lines=s.batch("eff_com_flash00",Mode::Alpha,tint);
                        for(int j=0;j<pulse->count;++j){
                            Slash line=pulse->line[j];
                            bool born=j==fresh;
                            bool dying=!born && line.r<.059f;
                            float ca=std::cos(line.angle),sa=std::sin(line.angle);
                            Vec along=x*ca+y*sa,normal=y*ca-x*sa;
                            Vec o=mid+normal*line.offset;
                            float r=size*line.r;
                            float taper=j%2?1.f:-1.f;
                            if(layer==1 && !born)continue;
                            if(layer>=2 && dying)continue;
                            if((layer==4 || layer==3) && born)continue;
                            if(layer<5){
                                float width=layer==0?3.36f:layer==1?2.74f:layer==2?1.98f:layer==3?1.67f:1.37f;
                                float lean=taper*(born?.48f:.38f);
                                ray(lines,o-along*2.61f,o+along*2.61f,r*width*(.92f+lean),r*width*(.92f-lean),
                                    .5f);
                            }else{
                                for(int k=0;k<(born?13:8);++k){
                                    Vec v=o+normal*((k%2?-1.f:1.f)*line.r*(k*(born?.101f:.15f)+(born?.00f:.45f)));
                                    Vec drift=normal*(.102f*std::sin(k*7.47f+j*4.55f));
                                    ray(lines,v-along*2.41f+drift,v+along*2.41f-drift,r*(born?.145f:.063f),r*(born?.34f:.102f),.5f);
                                }
                            }
                        }
                    }
                }else if(age<59){
                    // Let the response roll along the last diagonal. Keep a
                    // trace of the sparks and colour on the trailing edge.
                    Vec axis=x*.657f-y*.754f,across=x*.754f+y*.657f;
                    float late=age>=57?1.f:age>=55?.27f:0.f;
                    float early=age<51?1.f:0.f;
                    auto &dawn=s.batch("eff_com_flash00",Mode::Alpha,{.73f,.36f,.08f,.56f-.29f*late});
                    s.quad(dawn,mid,x*4.2f,y*2.1f,.5f,.5f,0,0);
                    Color hue={.826f-.081f*early+.068f*late,.824f-.124f*early-.011f*late,
                               .82f-.183f*early-.196f*late,.91f-.04f*late};
                    auto &wash=s.batch("eff_com_flash00",Mode::Alpha,hue);
                    for(int j=0;j<3;++j){
                        Vec c=mid+across*(.45f+.42f*early+.51f*late);
                        float reach=3.81f-.79f*early-1.11f*late;
                        ray(wash,c-axis*2.57f,c+axis*2.57f,size*reach,size*reach,.5f);
                    }
                    auto &core=s.batch("eff_com_flash00",Mode::Alpha,{.85f,.84f,.80f,.91f});
                    ray(core,mid-axis*2.44f,mid+axis*2.44f,size*.13f,size*.36f,.5f);
                    ray(core,mid+y*2.68f+x*.58f,mid-y*2.68f+x*.05f,size*.83f,size*.21f,.50f);
                }
            }
        }
    }



}

