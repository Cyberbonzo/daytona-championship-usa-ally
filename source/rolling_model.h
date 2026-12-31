// Rolling Start by Tak-John Cheung. See Rolling-Start-LICENSE.txt
    double countersteer = steer * q->steerInput < -0.05;
    double unwind = max(0, abs(q->steerInput) - abs(steer));
    double rate = countersteer ? 22 : steer == 0 ? 14 : q->isDrifting ? 9 + 9 * unwind : 11;
    q->steerInput = damp(q->steerInput, steer, rate, dt);
    double manualShift = !autopilot && manual && (gear!=oldGear);
    double downshift = manualShift && gear < oldGear && q->speed > 45;
    double upshift = manualShift && gear > oldGear;
    if ((gear!=oldGear) || autopilot || q->isDrifting) q->torqueDip = 0;
    if (upshift && timedShift && gear == oldGear + 1) {
      double early = smoothstep(SHIFT_MIN - shiftRpm, 0, 950);
      double late = sqrt(clamp((shiftRpm - SHIFT_MAX) / (LIMIT - SHIFT_MAX), 0, 1));
      q->torqueDip = .14 * max(early, late);
    }
    q->shiftCut *= exp(-3.1 * dt);
    q->brakeWindow = max(0, q->brakeWindow - dt);
    q->shiftWindow = max(0, q->shiftWindow - dt);
    if (!q->isDrifting && q->shiftWindow == 0) q->shiftKick = 0;
    if (downshift) {
      q->shiftCut = 0;
      q->shiftWindow = 0.5;
      q->shiftKick = min(2, q->shiftKick + oldGear - gear);
      if (q->isDrifting) {
        q->entryTorque = 1;
        q->rotationImpulse += 2.55 * min(2, oldGear - gear);
        q->rearSlip = min(1, q->rearSlip + 0.12);
      }
    } else if (upshift) {
      q->shiftWindow = q->brakeWindow = 0;
      if (!q->isDrifting) q->shiftKick = 0;
      if (q->isDrifting) {
        double overrun = smoothstep(q->speed - gearLimit, 0, 14);
        q->shiftCut = gear == 4 ? .19 : lerp(1, .32, overrun);
      }
    }
    double moving = min(1, q->speed / 47);
    double loadTarget = autopilot ? 0 : moving * lerp(0.16 * (1 - gas), 1, sqrt(brake));
    q->frontLoad = damp(q->frontLoad, loadTarget, loadTarget > q->frontLoad ? 21 : 4, dt);
    if (!autopilot && brake > (manual ? .09 : .18) && q->speed > 40 && !wallRecovery) {
      q->brakeWindow = manual ? .42 : .27;
    }
    if (!q->isDrifting && q->brakeWindow > 0 && q->speed > 40 &&
        abs(q->steerInput) > 0.36 && steer * q->steerInput > 0.05 && wallRecovery == 0) {
      q->entryTorque = manual ? min(1,q->shiftKick) : .87;
      q->slideDirection = sign(q->steerInput);
      q->rotationImpulse = 1.25 + 1.65 * q->frontLoad + 2.45 * q->shiftKick;
      q->isDrifting = true;
    }
    double gripYaw = -q->steerInput * moving * (0.13 + 0.06 * q->frontLoad);
    if (q->isDrifting) {
      q->brakeWindow = 0;
      double side = q->slideDirection;
      double turn = q->steerInput * side;
      double lock = max(0, turn * 0.68 + steer * side * 0.32);
      double counter = max(0, -turn);
      double angle = -q->driftAngle * side;
      double slip = angle - atan2(side * q->lateralVel, max(12, q->speed));
      double load = smoothstep(slip, 0, 0.44);
      double power = gas * (1 - brake) * (1 - q->shiftCut);
      double sustain = gear == 4 ? power * q->entryTorque *
        smoothstep(angle, .08, .25) * (1 - smoothstep(counter, .12, .65)) : 0;
      double preload = smoothstep(q->shiftKick, 1, 1.8);
      double feed = power * smoothstep(turn, .1, .75) * smoothstep(angle, .12, .35);
      q->rearSpin = damp(q->rearSpin, preload * feed, preload * feed > q->rearSpin ? 14 :
        0.5 + 6 * (1 - power) + 4 * counter + 5 * (1 - abs(steer)), dt);
      double carrySpin = gear == 4 ? q->rearSpin * power : 0;
      double spin = (0.23 + 0.5 * power + 0.24 * brake + 0.21 * load + 0.14 * q->frontLoad) * sqrt(lock) + sustain * .20 * (1 - lock);
      double torqueReserve=1-hairpinLoad*(1-smoothstep(GEAR_ACCEL[(int)gear],20,26));
      double loss = torqueReserve * clamp(spin + 0.3 * carrySpin + lock * q->shiftKick * 0.12, 0, 1) *
        smoothstep(q->speed, 30, 54) * (1 - q->shiftCut);
      double coast = gear == 4 ? 4.4 : 2.25;
      double release = gear == 4 ? smoothstep(q->rearSpin, .001, .025) * (1 - smoothstep(abs(steer), .08, .4)) : 0;
      double recovery = 4.2 + 6 * release + 1.8 * counter + coast * (1 - min(1, q->shiftKick)) * sq(1-lock) +
        3 * (1 - power) + 10 * q->shiftCut;
      q->rearSlip = damp(q->rearSlip, loss, loss > q->rearSlip ? 12 : recovery, dt);
      double impulse = q->rotationImpulse * (1 - exp(-19 * dt));
      q->rotationImpulse -= impulse;
      double grip = 1 - q->rearSlip;
      double catchLoad = smoothstep(counter, .04, .65);
      double driveTorque = (1 - .65 * catchLoad) * q->rearSlip * (5 * power * load + 4.7 * q->shiftKick + 4 * brake);
      double align = 27 * angle + 49 * grip * lerp(angle, slip, 0.25) + 17 * (angle*angle*angle);
      double cornerLoad = clamp(curvature * side * (q->speed*q->speed) / 55, -1, 1);
      double torque = (11 + 3 * q->frontLoad) * turn + driveTorque + 15 * carrySpin + 3.4 * sustain * (1 - lock) + 4 * cornerLoad * q->rearSlip - align;
      double damping = 8 + 4.4 * grip + 2 * catchLoad;
      double oldRate = q->yawRate;
      q->yawRate = damp(oldRate, -side * (torque + impulse / dt) / damping, damping, dt);
      q->driftAngle += (oldRate + q->yawRate) * 0.5 * dt;
      q->shiftKick *= exp(-(gear == 4 ? 2.4 : .95) * dt);
      if ((q->rearSlip < 0.26 && q->rotationImpulse < 0.12 && -q->driftAngle * side < 0.26) ||
          q->speed < 32 || autopilot) {
        q->rearSpin = 0;
        q->isDrifting = false;
        q->shiftKick = q->rotationImpulse = 0;
      }
    } else {
      q->rearSlip = damp(q->rearSlip, 0, 5, dt);
      double oldRate = q->yawRate;
      q->yawRate = damp(oldRate, (gripYaw - q->driftAngle) * 9, 16, dt);
      q->driftAngle += (oldRate + q->yawRate) * 0.5 * dt;
    }
    double slideLoad = q->rearSlip;
    q->tailFloat = damp(q->tailFloat, slideLoad, slideLoad > q->tailFloat ? 18 : q->isDrifting ? 1.55 : 2.35, dt);
    double tight = smoothstep(abs(curvature), .0052, .0075);
    double demand = tight * smoothstep(q->speed, 76, 86);
    double rotation = 1 - smoothstep(demand, 0, 0.8) * (1 - q->entryTorque);
    double trail = (1 - sq(1-q->tailFloat)) * rotation;
    if (!q->isDrifting && q->tailFloat < .025) q->entryTorque = 0;
    double slipAngle = q->driftAngle + atan2(q->lateralVel, max(12, q->speed));
    double bind = smoothstep(abs(slipAngle), .31, .56) *
      smoothstep(q->steerInput * q->slideDirection, .55, .97) * slideLoad;
    double skid = q->entryTorque * smoothstep(abs(slipAngle), .09, .35) * slideLoad;
    double slideDrag = skid * max(0, q->speed - 81.25) * 2.15;
    double tyreDrag = (5.2 + 1.5 * smoothstep(abs(slipAngle),.39,.62)) * bind + sq(max(0, abs(slipAngle) - 0.37)) *
      (39 + 35 * smoothstep(abs(slipAngle), 0.48, 0.76));
    double transfer = gear == 3 ? q->rearSpin * .78 : 0;
    double powerLoad = (gear == 4 ? 1 : transfer) * gas * (1 - brake) * q->entryTorque;
    double traction = powerLoad * smoothstep(abs(curvature) * (q->speed*q->speed), 40, 56) * (1 - smoothstep(q->shiftWindow, 0, .13));
    double slipMagnitude = abs(slipAngle);
    double hookup = powerLoad * (1 - smoothstep(slipMagnitude, .15, .43));
    double engaged = 1 - smoothstep(q->shiftCut, .03, .095);
    double broadside = powerLoad * bind * engaged * smoothstep(slipMagnitude, .555, .71)
      * 24 * smoothstep(q->speed, 59, 85);
    double resistance = 5.5 + 6 * smoothstep(slipMagnitude, .46, .72) * q->rearSpin;
    double plough = tightTurn * (1-q->entryTorque) * smoothstep(q->speed,58,74)
      * smoothstep(abs(q->steerInput),.35,.95) * 10;
    double streetScrub = harbour ? tightTurn * .45 *
      clamp(abs(curvature) * (q->speed*q->speed) - 87, 0, 85) : 0;
    double scrub = streetScrub + plough + broadside + slideDrag * (1 - .20 * traction) * (1 - .65 * hookup)
      + tyreDrag * (1 - .80 * traction) / (1 + powerLoad * tyreDrag / resistance);
    double bend = smoothstep(abs(curvature), 0.0052, 0.009);
      double coastDrag = (q->isDrifting ? 12 : 8.5) * min(1, q->speed / 6);
      double coasting = q->speed - coastDrag * dt;
      double brakeForce = 38 - 25 * max(0, moving - q->frontLoad);
      double braking = q->speed - lerp(brakeForce, 18, slideLoad) * dt;
      double gearMax = gearLimit;
      double cornerLoss = bend * 8.8 * (1 - trail);
      double cap = gear == 4 ? gearMax - cornerLoss + draftHeadroom(wake, gear) : gearMax;
      if (q->speed < cap) {
        double fade = (manual&&gear<4&&!q->isDrifting&&q->shiftWindow==0&&q->speed<=gearLimit) ? smoothstep(q->speed / gearMax * LIMIT, SHIFT_MAX, LIMIT) : 0;
        double minimum = GEAR_MIN_SPEED[(int)gear];
        double pull = harbour && gear > 2 && !recoveringGear
          ? lerp(.18, 1, smoothstep(q->speed, .76 * minimum, minimum)) : 1;
        double drive = enginePull(q->speed, gear, manual) * pull
          * (1 - .55 * fade) * (1 - .84 * smoothstep(q->torqueDip, 0, .12));
        double grip = recoveryGrip(wallScrub);
        q->speed = min(cap, q->speed + (drive + draftPull(wake)) * grip * (1 - .53 * skid * (1 - hookup)) * dt);
      } else {
        double blip = q->brakeWindow > 0 || q->isDrifting
          ? smoothstep(q->shiftWindow, 0, .13) : .83 * smoothstep(q->shiftWindow, .33, .4);
        double overrun = smoothstep(q->speed / gearMax, 1.19, 1.70);
        double coupling = (1 - (0.98 - 0.09 * overrun) * trail) * (1 - 0.97 * gas * blip);
        q->speed = damp(q->speed, cap, gear == 4 ? 1.25 : 1.7 * coupling, dt);
        coasting = min(coasting, q->speed);
        braking = min(braking, coasting);
      }
      q->speed = lerp(lerp(coasting, q->speed, gas), braking, brake) - scrub * dt;
    q->speed = clamp(q->speed, 0, 98);
    double outward = -curvature * (q->speed*q->speed) * 0.32 - sin(bank) * 8 * moving;
    double load = abs(curvature) * (q->speed*q->speed);
    double saturation = smoothstep(q->speed, 76, 82) * smoothstep(abs(curvature), .0056, .0076);
    double overload = smoothstep(load, 32, 46) * smoothstep(q->speed, 68, 84) * (1 + .38 * saturation);
    double frontDemand = .21 + .44 * smoothstep(abs(q->steerInput), .64, 1);
    double push = autopilot ? 0 : overload * (1 - q->frontLoad) * (1 - smoothstep(trail, .035, frontDemand));
    q->frontSlip = damp(q->frontSlip, push, push > q->frontSlip ? 2.2 : 9, dt);
    double steering = q->steerInput * moving * 20.5;
    double outside = sign(outward);
    double opening = max(0, steering * outside);
    double gripOutward = outward + outside * q->frontSlip * max(0, 1.1 * abs(outward) - opening / max(1, q->frontSlip));
    double turningIn = smoothstep(q->steerInput * q->slideDirection, -0.1, 0.85);
    double turnGrip = min(1, q->speed / 82);
    double slideTurn = (steering * lerp(0.22, 0.58, turningIn) - sin(q->driftAngle) * (17 - 4 * q->rearSpin)) * turnGrip;
    double carry = .52 * smoothstep(abs(q->driftAngle), .08, .35) * (1 - smoothstep(abs(q->steerInput), .04, .62));
    double inwardYaw = outside * q->driftAngle;
    double bendDemand = smoothstep(load, 46, 55) * smoothstep(q->speed, 65, 81);
    double shallow = 1 - smoothstep(inwardYaw, .36, .61);
    double wash = (q->isDrifting ? outside : 0) * 7.1 * bendDemand * shallow * smoothstep(q->rearSlip, .25, .65);
    double excess = outside * max(0,load-94) * .76 * tightTurn;
    double desired = autopilot ? (3.5 * 1 - lateral) * 3 :
      excess + lerp(steering + gripOutward, slideTurn + wash + outward * (carry + lerp(0.28, 0.65, turningIn)), trail);
    double correcting = steer * q->lateralVel < 0 && steer * q->steerInput > 0;
    double pullingAway = wallRecovery > 0 && steer * lateral < 0;
    double response = lerp(correcting || pullingAway ? 18 : 10.5, 5.2, trail);
    q->lateralVel = damp(q->lateralVel, desired, response, dt);
