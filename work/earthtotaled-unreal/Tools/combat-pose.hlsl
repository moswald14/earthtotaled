// Local centimetres match the original warden, brood, walker and animal meshes.
// Collision uses their original geometry. A foot stays planted during its backstroke.
float t=Motion.x, stride=Motion.y, strike=Motion.z, side=Local.y>=0?1:-1;
float scale=max(.1,Frame.z);
float3 p=Local/scale, d=0;
float wave=sin(t), step=sin(t+(side<0?3.14159:0));
if(Rig<2.5) {
    // Opposed legs and counter-swinging arms on the Warden and Hollow Walker.
    float hip=Rig<1.5?106:90, shoulder=Rig<1.5?146:136;
    float leg=saturate((hip-p.z)/hip);
    float arm=smoothstep(Rig<1.5?26:16,Rig<1.5?37:26,abs(p.y))*saturate((shoulder+5-p.z)/28);
    d.x+=leg*step*29*stride-arm*step*13*stride;
    d.z+=leg*max(0,cos(t+(side<0?3.14159:0)))*12*stride;
    d.z+=(1-leg)*(cos(2*t)*2.4-1)*stride;
    d.y+=(1-leg)*wave*2.7*stride;
    d.x+=strike*(arm*(Rig<1.5?-12:24)+saturate((p.z-95)/70)*6);
    d.z+=strike*arm*8;
}else if(Rig<6.5){
    // Alternating insect tripods. Fourier-free wing beats pivot at their roots.
    float leg=smoothstep(17,42,abs(p.y))*saturate((80-p.z)/32);
    float pair=p.x<-19?0:p.x<6?1:2;
    float theta=t+3.14159*(pair+(side<0?1:0));
    d.x+=sin(theta)*leg*19*stride;
    d.z+=max(0,cos(theta))*leg*14*stride;
    d.z+=(1-leg)*cos(2*t)*1.8*stride;
    float wing=Rig>5.5?smoothstep(18,44,abs(p.y))*smoothstep(69,77,p.z):0;
    d.z+=wing*(abs(p.y)-14)*.28*sin(t*2);
    float face=smoothstep(4,53,p.x)*smoothstep(25,55,p.z);
    d.x+=strike*face*16;d.z-=strike*face*7;
    d.y+=side*abs(strike)*smoothstep(39,61,p.x)*3;
}else if(Rig<7.5){
    // Each fan turns inside its own guard, with opposite rotation on adjacent rotors.
    float2 hub=float2(p.x<0?-17:14,side*22),blade=p.xy-hub;
    if(length(blade)<11.6&&abs(p.z)<1.6&&abs(p.y)>11){
        float a=t*3*side*(hub.x<0?1:-1);
        d.xy+=float2(cos(a)*blade.x-sin(a)*blade.y,sin(a)*blade.x+cos(a)*blade.y)-blade;
    }
    d.z+=sin(t*.8)*1.6+side*stride*1.8;d.x-=8*strike;
}else if(Rig<8.5){
    float legs=saturate((72-p.z)/60),g=t+3.14159*((side<0?1:0)+(p.x<0?1:0));
    d.x+=sin(g)*legs*22*stride;
    d.z+=max(0,cos(g))*legs*10*stride;
    d.x+=strike*smoothstep(0,42,p.x)*14;
    d.z-=strike*smoothstep(0,42,p.x)*8;
}else{
    float shell=smoothstep(29,83,p.z);
    d.y+=side*shell*(1.6*sin(t)+abs(strike)*4);
    d.z+=shell*(1.5*sin(t)+strike*5);
}
d*=scale;
// The knees give first, then the upper body folds. As the fall turns horizontal,
// release the brace and let the limbs settle with the rest of the body.
if(Frame.w>0.0 && Rig>1.5 && Rig<2.5){
    float fall=saturate(Frame.w);
    float brace=smoothstep(0,.29,fall)*(1-smoothstep(.40,.88,fall));
    float thigh=saturate(1-abs(Local.z-46)/45);
    float spine=smoothstep(82,153,Local.z);
    float arm=smoothstep(14,32,abs(Local.y))*smoothstep(67,105,Local.z);
    d.x+=brace*(25*thigh+15*spine+23*arm);
    d.y+=brace*side*(arm*14+thigh*3);
    d.z-=brace*(spine*16+arm*8);
}
return float3(Frame.x*d.x-Frame.y*d.y,Frame.y*d.x+Frame.x*d.y,d.z);
