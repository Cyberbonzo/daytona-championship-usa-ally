// Local player only. Drift equations adapted from Rolling Start by
// Tak-John Cheung (MIT), as used by the Scud Race integration.
#include <math.h>
#include <string.h>
#define abs __builtin_fabs
#define sqrt __builtin_sqrt
#define false 0
#define true 1
static double min(double a,double b){return a<b?a:b;}
static double max(double a,double b){return a>b?a:b;}
static double sq(double x){return x*x;}
static double clamp(double x,double a,double b){return max(a,min(x,b));}
static double sign(double x){return (x>0)-(x<0);}
static double smoothstep(double x,double a,double b){double t=clamp((x-a)/(b-a),0,1);return t*t*(3-2*t);}
static double lerp(double a,double b,double t){return (1-t)*a+b*t;}
static double damp(double a,double b,double k,double dt){return lerp(a,b,1-exp(-k*dt));}
static const double GEAR_ACCEL[]={0,34,26,20,14.5},GEAR_MIN_SPEED[]={0,0,24,44,62};
static double limit(int g,int mt){return g==4?(mt?325.:315.)/3.6:g==3?73:g==2?54:34;}
static double enginePull(double v,int g,int mt){return GEAR_ACCEL[g]*(1.15-.55*v/limit(g,mt))*(1-.5*smoothstep(v,60,86));}
static double recoveryGrip(double scrub){return 1-.88*smoothstep(scrub,0,.42);}
static double draftHeadroom(double wake,int gear){return gear==4?7*wake:0;}
static double draftPull(double wake){return 6*wake;}
typedef struct {
 double speed,steerInput,isDrifting,frontLoad,brakeWindow,shiftWindow,shiftKick,entryTorque,rotationImpulse,rearSlip,slideDirection,driftAngle,lateralVel,shiftCut,rearSpin,yawRate,tailFloat,frontSlip,torqueDip;
} Model;
static void physics(Model *q,double steer,double gas,double brake,int gear,int oldGear,int manual,double curvature,double bank,double lateral,double wallRecovery,double wallScrub){
 const double dt=1./120,SHIFT_MIN=8500,SHIFT_MAX=8800,LIMIT=9000;
 double gearLimit=limit(gear,manual),shiftRpm=q->speed/limit(oldGear,manual)*LIMIT;
 int timedShift=manual&&oldGear<4&&!q->isDrifting&&q->shiftWindow==0&&q->speed<=limit(oldGear,manual)&&brake<.1&&gas>.1;
 q->torqueDip=max(0,q->torqueDip-dt);
 int harbour=abs(curvature)>.012,autopilot=0,recoveringGear=0;
 double tightTurn=smoothstep(abs(curvature),.012,.018),hairpinLoad=smoothstep(abs(curvature),.027,.035),wake=0;
 #include "rolling_model.h"
}

static Model car;
static int previousGear, active;
static double curve, cooldown;
void clear_drift(void){
    memset(&car,0,sizeof car);
    active=previousGear=0;
    curve=cooldown=0;
}
// Input in SI units. Advance twice per Daytona physics frame. Keep Daytona's
// speed, traction during ordinary driving, and collision response authoritative.
int slide(double speed,double steering,double gas,double brake,int gear,int manual,
          double bend,double bank,double slip,double *target){
    if(speed<12 || speed>110 || gear<1 || gear>4 || !isfinite(speed)){
        clear_drift();
        return 0;
    }
    curve=damp(curve,clamp(bend,-.05,.05),7.5,1./60);
    if(!previousGear)previousGear=gear;
    if(!active){
        car.driftAngle=-slip;
        car.lateralVel=0;
        car.yawRate=0;
    }
    int engaged=0;
    for(int i=0;i<2;++i){
        car.speed=speed;
        physics(&car,steering,gas,brake,gear,previousGear,manual,curve,bank,0,0,0);
        previousGear=gear;
        if(car.isDrifting)engaged=1;
    }
    if(engaged){ active=1; cooldown=.43; }
    if(!active)return 0;
    double angle=-(car.driftAngle+atan2(car.lateralVel,speed));
    if(!isfinite(angle)){clear_drift();return 0;}
    if(!engaged){
        cooldown-=1./60;
        if(cooldown<=0 || (fabs(slip)<.025 && fabs(angle)<.055)){
            active=0;
            return 0;
        }
        angle*=smoothstep(cooldown,0,.43);
    }
    *target=clamp(angle,-.86,.86);
    return engaged?1:2;
}
