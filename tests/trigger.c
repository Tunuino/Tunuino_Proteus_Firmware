#include "../inputs/trigger.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>
#include "recovery.h"

static void rev(decoder *d,uint32_t *t,unsigned us,bool home) {
    for(unsigned i=0;i<d->cfg.teeth-d->cfg.missing;i++) {
        if(i==2 && home) trigger_edge(d,*t+us/2,true);
        *t+=us*(i?1:1+d->cfg.missing);
        trigger_edge(d,*t,false);
    }
}
static void check_wheels(void) {
    static const struct { unsigned id,n,angle[33]; } samples[]={
        {5,7,{0,60,120,180,240,290,300,360}},
        {12,30,{0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,200,210,220,230,240,250,260,270,280,290,320,350,360}},
        {23,30,{0,10,20,30,40,50,60,70,80,90,100,110,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,320,350,360}},
        {26,32,{0,10,20,30,40,50,60,70,80,90,100,110,120,130,150,160,170,190,200,210,220,230,240,250,260,270,280,290,300,310,330,340,360}},
        {32,31,{0,10,20,30,40,50,60,70,80,90,100,110,120,130,165,175,185,195,205,215,225,235,245,255,265,275,285,295,305,315,325,360}},
        {46,13,{0,30,60,90,120,150,180,210,240,270,300,330,340,360}},
        {84,32,{0,10,20,30,40,50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200,210,240,250,260,270,280,290,300,310,320,330,360}},
        {87,22,{0,15,30,45,60,75,90,105,120,135,150,165,180,195,210,240,255,270,285,300,315,330,360}},
        {92,32,{0,10,20,30,40,50,60,70,80,90,100,110,120,130,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,350,360}},
        {100,32,{0,10,20,30,40,50,60,70,80,110,120,130,140,150,160,170,180,190,200,210,220,230,240,250,260,270,280,290,300,310,320,350,360}},
    };
    decoder d;
    trig_settings cfg={.crank=D1,.missing=255};
    assert(!trigger_setup(&d,cfg));
    for(unsigned k=0;k<sizeof samples/sizeof *samples;k++){
        cfg.teeth=samples[k].id;
        unsigned n=samples[k].n;
        for(unsigned j=0;j<sizeof samples/sizeof *samples;j++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-800;
            trigger_edge(&d,t,false);
            unsigned m=samples[j].n;
            bool same=k==j || (cfg.teeth==84 && samples[j].id==100)
                           || (cfg.teeth==100 && samples[j].id==84);
            for(unsigned i=0;i<4*m;i++){
                unsigned p=(i+3)%m;
                t+=(samples[j].angle[p+1]-samples[j].angle[p])*(100+(i%3));
                trigger_edge(&d,t,false);
                assert(!d.report.phase);
                if(!same || i+1<2*n) assert(!d.report.sync);
            }
            if(same){
                assert(d.report.sync && d.report.rpm>1600 && d.report.rpm<1700);
                trigger_edge(&d,t+100,false);
                assert(!d.report.sync && !d.report.rpm && d.report.losses==1);
            }
        }
        assert(trigger_setup(&d,cfg));
        for(unsigned i=0;i<=2*n;i++)
            trigger_edge(&d,36000*(i/n)+100*samples[k].angle[i%n],false);
        assert(d.report.sync && d.report.rpm==1667);
        trigger_tick(&d,600000);
        assert(!d.report.sync && d.report.fault==TR_TIMEOUT);
    }
    cfg.home=D1;
    assert(!trigger_setup(&d,cfg));
    puts("PASS: trigger manufacturer profiles, cross rejection and timeout");
}
#include "patterns.inc"
static void check_tdc(void){
    decoder d;
    const unsigned counts[]={1,1,5,4,5,5,7,9,9,37,37};
    for(unsigned id=110;id<=120;id++){
        trig_settings cfg={.crank=D1,.teeth=id,.missing=255};
        unsigned n=counts[id-110],cycle=id==111?7200:3600;
        if(id>=113){
            assert(!trigger_setup(&d,cfg));
            cfg.extra=3600/(n-1)/4;
        }
        assert(trigger_setup(&d,cfg));
        uint32_t t=0;
        trigger_edge(&d,0,false);
        for(unsigned j=0;j<4;j++){
            unsigned pos=0;
            for(unsigned i=0;i<n;i++){
                unsigned pitch=n>1?3600/(n-1):cycle;
                bool before=id==113 || id==114 || id==117 || id==119;
                pos=id<=111?cycle:id==112?(i==4?3600:(i+1)*600):
                    before?(i==n-2?3600-cfg.extra:i==n-1?3600:(i+1)*pitch):
                    i==0?cfg.extra:i*pitch;
                trigger_edge(&d,t+pos*10,false);
                if(j>=2) assert(d.report.sync && d.report.angle10==pos%cycle);
            }
            t+=cycle*10;
        }
        assert(d.report.rpm==1667 && d.report.phase==(id==111));
        assert(tdc_position(&d.report,900,false)==cycle-900);
        assert(tdc_position(&d.report,900,true)==2700);
        trigger_tick(&d,t+500001);
        assert(!d.report.sync && !d.report.angle10);
    }
    puts("PASS: TDC, flip, timeout and 11 additional profiles");
}
static void reference_polarities(void){
    // All fixed F11 packet variants, including crank-only alternatives.
    const unsigned ids[]={128,187,166,6,171,186,39,65,144,162,46,139,168,37,143,
        154,178,145,174,3,150,138,155,179,121,136,142,183,158,180,159,181,
        160,182,184,188,156,185,161,176,157,177,189,112,149,135,151,26,111,
        110,36,152,12,23,95,165,175,190,191,137,122,123,124,125,129,130,131,134,140};
    for(unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++){
        unsigned id=ids[i];
        trig_settings cfg={.crank=D1,.home=D2,.teeth=id,.missing=255,.home_falling=id==125};
        bool both=id==3 || (id>=158 && id<=160) || (id>=180 && id<=182);
        unsigned primary=both?3:(id==122 || id==123 || id==190)?2:1;
        unsigned secondary=id==130?3:(id==125 || id==178 || id==186)?2:primary;
        assert(trigger_edges(cfg,false)==primary && trigger_edges(cfg,true)==secondary);
    }
    for(unsigned f=0;f<4;f++){
        trig_settings cfg={.crank=D1,.home=D2,.teeth=60,.missing=2,.falling=f&1,.home_falling=f>>1};
        assert(trigger_edges(cfg,false)==1+(f&1) && trigger_edges(cfg,true)==1+(f>>1));
    }
    decoder d;
    for(unsigned slot=0;slot<9;slot++){
        assert(trigger_setup(&d,(trig_settings){.missing=255,.teeth=121,.crank=D1,.home=D2}));
        for(unsigned i=0;i<40;i++)for(unsigned j=0;j<9;j++){
            unsigned t=i*6000+j*600;
            trigger_edge(&d,t,false);
            if(i%12==3 && j==slot){
                trigger_edge(&d,t+300,true);
                if(slot==8)assert(!d.report.phase && d.report.fault==TR_AMBIGUOUS);
            }
            if(slot<8 && i>=28){
                assert(d.report.phase && d.report.angle10==((i-3)%12)*600+j*60);
            }
        }
        assert(d.report.phase==(slot<8));
    }
    puts("PASS: F11 edge masks, Mercury reference and excluded gap");
}
static void check_special(void){
    decoder d;
    for(unsigned id=122;id<=123;id++){
        unsigned n=id==122?4:6;
        assert(trigger_setup(&d,(trig_settings){.missing=255,.teeth=id,.crank=D1,.home=D2}));
        for(unsigned i=0;i<4*n;i++) trigger_edge(&d,72000/n*i,i%n>=n/2);
        assert(d.report.phase && d.report.rpm==1667);
        trigger_edge(&d,288000,true);
        assert(!d.report.sync);
    }
    assert(trigger_setup(&d,(trig_settings){.missing=255,.teeth=121,.crank=D1,.home=D2}));
    for(unsigned i=0;i<36;i++){
        for(unsigned j=0;j<9;j++){
            trigger_edge(&d,i*6000+j*600,false);
            if(i%12==3 && j==7) trigger_edge(&d,i*6000+4400,true);
        }
    }
    assert(d.report.phase && d.report.rpm==1667);
    trig_settings cfg={.missing=255,.teeth=124,.crank=VR1,.home=VR2};
    assert(!trigger_setup(&d,cfg));
    cfg.extra=D2;
    assert(trigger_setup(&d,cfg));
    for(unsigned i=0;i<810;i++){
        trigger_edge(&d,i*400,false);
        if(i%135==0) trigger_edge(&d,i*400+100,true);
        if(i%270==50) audi_input(&d,i*400+150,2);
    }
    assert(d.report.rpm==1111 && d.report.phase && d.report.sync);
    trigger_edge(&d,810*400,false);
    trigger_edge(&d,811*400,false);
    assert(!d.report.phase && !d.report.sync);
    puts("PASS: Audi 135, Mercury BBC and D-Jet 4/6");
}
static void primary_loggers(void){
    const unsigned counts[]={21,33,17,32,30};
    for(unsigned m=0;m<5;m++){
        unsigned n=counts[m],id=187+m;
        decoder d;
        trig_settings cfg={.crank=m?D1:VR1,.home=D2,.teeth=id,.missing=255};
        assert(!trigger_setup(&d,cfg));cfg.home=0;
        if(m==0 || m==3){
            cfg.crank=m?VR1:D1;assert(!trigger_setup(&d,cfg));cfg.crank=m?D1:VR1;
        }
        assert(pattern_edges(cfg)==(m==3?2:1));
        for(unsigned start=0;start<n;start++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-12000;
            for(unsigned k=0;k<5*n;k++){
                unsigned j=(start+k)%n;
                trigger_sample(&d,t,false,m==3);
                if(k>=3*n){
                    assert(d.report.rpm==1667 && !d.report.phase && d.report.sync==(m!=2));
                    if(m!=2 && !j)assert(!d.report.angle10);
                }
                unsigned units=m==0?(j==9?3:j==20?2:1):
                    m==1?(j==16?2:j==32?3:1):
                    m==2?(j==15?2:1):
                    m==3?((j==8 || j==30)?3:1):
                    ((j==11 || j==27 || j==28)?3:1);
                t+=units*(m?1000:1500);
            }
            trigger_sample(&d,t,false,m!=3);
            assert(!d.report.sync && !d.report.rpm && d.report.fault==TR_INTERVAL);
            for(unsigned k=1;k<=5*n;k++)trigger_sample(&d,t+k*1000,false,m==3);
            assert(!d.report.sync && !d.report.rpm);
        }
    }
    puts("PASS: Catalyst EVO-X QG18 K12B M15A primary patterns, all offsets and polarity");
}
static void reference_edges(void){
    decoder d;
    for(unsigned n=6;n<=8;n+=2){
        trig_settings cfg={.crank=D1,.teeth=n==6?39:65,.missing=255};
        unsigned pitch=7200/n;
        for(unsigned start=0;start<n;start++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-15000;
            for(unsigned k=0;k<5*n;k++){
                unsigned j=(start+k)%n;
                trigger_sample(&d,t,false,false);
                if(k>=3*n){
                    assert(d.report.phase && d.report.sync);
                    assert(d.report.angle10==pitch*j+(j==n-1?pitch/4:0));
                }
                t+=10*(j==n-2?pitch*5/4:j==n-1?pitch*3/4:pitch);
            }
            trigger_sample(&d,t,false,true);
            assert(!d.report.phase && !d.report.sync && d.report.fault==TR_INTERVAL);
        }
    }
    const unsigned ids[]={125,178,186};
    for(unsigned i=0;i<3;i++){
        trig_settings cfg={.crank=i==1?VR1:D1,.home=D2,.teeth=ids[i],.missing=255,
                           .extra=i?0:12,.home_falling=i==0};
        assert(trigger_setup(&d,cfg));
        assert(trigger_falling(cfg,true) && !trigger_falling(cfg,false));
        trigger_sample(&d,1000,false,false);
        trigger_sample(&d,1500,true,false);
        assert(d.report.fault==TR_HOME && !d.report.sync);
        trigger_sample(&d,2000,false,true);
        assert(d.report.fault==TR_INTERVAL && !d.report.phase);
    }
    puts("PASS: PIP 6/8 all reference positions, CBR Jeep Viper edge checks");
}
static void check_more(void){
    decoder d;
    trig_settings cfg={.crank=D1,.home=D2,.teeth=125,.missing=255,.extra=12,.home_falling=true};
    assert(trigger_setup(&d,cfg));
    for(unsigned i=0;i<96;i++){
        trigger_edge(&d,i*1000,false);
        if(i%24==0 || i%24==2 || i%24==13) trigger_edge(&d,i*1000+300,true);
        if(i==75) assert(d.report.phase && d.report.rpm==5000 && d.report.angle10==0);
    }
    assert(d.report.sync);
    for(unsigned i=96;i<99;i++) trigger_edge(&d,i*1000,false);
    assert(!d.report.sync && !d.report.phase);
    for(unsigned id=126;id<=127;id++){
        unsigned n=id==126?36:60,gap=id==126?1:2;
        cfg=(trig_settings){.crank=D1,.teeth=id,.missing=255,.extra=n/2};
        assert(!trigger_setup(&d,cfg));
        cfg.extra=11;
        assert(trigger_setup(&d,cfg));
        for(unsigned i=0;i<=4*n;i++){
            unsigned j=i%n;
            if(j>=n-gap || (j>=11-gap && j<11))continue;
            trigger_edge(&d,i*(36000/n),false);
        }
        assert(d.report.rpm==1667 && d.report.sync && !d.report.phase);
    }
    puts("PASS: CBR Home and configurable split gaps");
}
static void alternating(void){
    decoder d;
    trig_settings cfg={.crank=D1,.teeth=128,.missing=255};
    assert(!trigger_setup(&d,cfg));
    cfg.home=D1;
    assert(!trigger_setup(&d,cfg));
    cfg.home=D2;
    for(unsigned start=0;start<2;start++){
        assert(trigger_setup(&d,cfg));
        uint32_t t=UINT_MAX-8000;
        for(unsigned j=0;j<20;j++,t+=10000){
            bool secondary=(start+j)%2;
            trigger_edge(&d,t,secondary);
            assert(!d.report.phase);
            if(j<4)assert(!d.report.sync);
            if(j>=5){
                assert(d.report.sync && d.report.rpm==3000);
                assert(d.report.angle10==(secondary?1800:0));
            }
        }
        trigger_edge(&d,t,!start);
        assert(!d.report.sync && !d.report.rpm && d.report.losses==1);
        for(unsigned j=0;j<10;j++)trigger_edge(&d,t+=10000,j%2);
        assert(d.report.sync && !d.report.phase);
        trigger_tick(&d,t+500001);
        assert(!d.report.sync && d.report.fault==TR_TIMEOUT);
    }
    assert(trigger_setup(&d,cfg));
    for(unsigned j=0;j<16;j++)trigger_edge(&d,j*10000,false);
    assert(!d.report.sync && !d.report.rpm);
    for(unsigned j=0;j<20;j++)trigger_edge(&d,200000+j*10000+(j%2)*4000,j%2);
    assert(!d.report.sync && !d.report.phase);
    puts("PASS: alternating crank, polarity order, rollover, dropout, recovery and bad spacing");
}
static void multi_tests(void){
    decoder d;
    trig_settings cfg={.crank=D1,.home=D2,.missing=255};
    for(unsigned id=129;id<=132;id++){
        cfg.teeth=id;
        cfg.extra=id==129?12:id==132?0xc66:0;
        unsigned cycle=id==129?12:id==130?4:24;
        for(unsigned start=0;start<cycle;start++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-8000;
            for(unsigned i=0;i<cycle*6;i++,t+=2000){
                unsigned k=(start+i)%cycle;
                trigger_edge(&d,t,false);
                if(id==130){
                    if(k<3)trigger_sample(&d,t+500,true,k==1);
                    if(k==2)trigger_sample(&d,t+1500,true,true);
                }else if(!k || (id!=129 && (k==6 || k==12)))
                    trigger_edge(&d,t+500,true);
                if(i<cycle)assert(!d.report.sync);
            }
            assert(d.report.phase && d.report.sync && d.report.rpm==60000/cycle);
            assert(d.report.tooth==(start+cycle-2)%cycle);
            for(unsigned i=0;i<=cycle;i++,t+=2000)trigger_edge(&d,t,false);
            assert(!d.report.sync && !d.report.rpm && d.report.losses==1);
        }
        assert(trigger_setup(&d,cfg));
        trigger_edge(&d,500,false);trigger_edge(&d,505,true);
        assert(d.report.fault==TR_AMBIGUOUS);
    }
    cfg.extra=0x4242;assert(!trigger_setup(&d,cfg));
    cfg.extra=0x1234;assert(trigger_setup(&d,cfg));
    cfg.extra=0x102;assert(!trigger_setup(&d,cfg));
    cfg.teeth=134;cfg.extra=(D1<<8)|100;
    assert(!trigger_setup(&d,cfg));
    cfg.crank=VR1;cfg.home=VR2;
    assert(trigger_setup(&d,cfg));
    for(unsigned i=0;i<600;i++){
        trigger_edge(&d,i*400,false);
        if(i%100==0)trigger_edge(&d,i*400+100,true);
        if(i%200==50)audi_input(&d,i*400+150,2);
    }
    assert(d.report.sync && d.report.phase && d.report.rpm==1500);
    trigger_tick(&d,900000);
    assert(!d.report.phase && !d.report.sync && d.report.fault==TR_TIMEOUT);
    puts("PASS: multitooth cam, EVO, F20C, measured Home, S14");
}
static void symmetry_tests(void){
    for(unsigned id=135;id<=137;id++){
        unsigned pitch=id==135?22:id==136?18:30;
        unsigned n=pitch-(id==136?1:2);
        for(unsigned start=0;start<n;start++){
            decoder d;
            trig_settings cfg={.crank=D1,.home=D2,.missing=255,.teeth=id};
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-23000;
            for(unsigned i=0;i<18*n;i++){
                unsigned k=(start+i)%n;
                trigger_edge(&d,t,false);
                if(i<10*n)assert(!d.report.phase && !d.report.sync);
                if(i==6*n || i==10*n)trigger_edge(&d,t+300,true);
                if(i==11*n)assert(d.report.sync && d.report.phase && d.report.rpm==(30000+pitch/2)/pitch);
                t+=1000*(k==n-1?pitch-n+1:1);
            }
            assert(!d.report.phase && !d.report.sync && d.report.losses==1);
            cfg.home=OFF;assert(trigger_setup(&d,cfg));
            for(unsigned i=0;i<8*n;i++){
                trigger_edge(&d,t,false);
                t+=1000*(i%n==n-1?pitch-n+1:1);
                assert(!d.report.phase && !d.report.sync);
            }
            assert(d.report.rpm==(30000+pitch/2)/pitch);
        }
    }
    puts("PASS: Renix even, Mini SPI and TDI symmetry, phase loss and rollover");
}
static void paired_tests(void){
    // Tenths of a crank degree. Arbitrary bench offsets, not a TDC calibration.
    const unsigned nb[]={0,1100,1800,2900,3600,4700,5400,6500};
    const unsigned k20[]={0,300,600,900,1200,1500,1800,2100,2400,2700,3000,3300,3400};
    const unsigned nbCam[]={0,3190,3600},kCam[]={0,1800,3600,5400,5950};
    const unsigned old[]={0,1000,1800,2800,3600,4600,5400,6400};
    for(unsigned variant=0;variant<4;variant++){
        unsigned id=variant==3?168:variant==2?150:138+variant;
        unsigned n=(id!=139 && id!=168)?8:26,m=(id!=139 && id!=168)?3:5;
        for(unsigned shift=25;shift<300;shift+=50){
            decoder d;
            trig_settings cfg={.crank=D1,.teeth=id,.missing=255};
            assert(!trigger_setup(&d,cfg));cfg.home=D2;
            assert(trigger_setup(&d,cfg));
            uint32_t base=UINT_MAX-100000;
            for(unsigned cycle=0;cycle<8;cycle++){
                unsigned i=0,j=0;
                while(i<n || j<m){
                    unsigned a=i==n?7200:id==150?old[i]:id==138?nb[i]:k20[i%13]+3600*(i/13);
                    unsigned b=j==m?7200:shift+((id!=139 && id!=168)?nbCam[j]:kCam[j]);
                    if(a<b){trigger_edge(&d,base+a*10,false);i++;}
                    else{
                        if(cycle<6)trigger_edge(&d,base+b*10,true);
                        j++;
                    }
                }
                if(cycle==5)assert(d.report.sync && d.report.phase && d.report.rpm==1667);
                base+=72000;
            }
            assert(!d.report.phase && d.report.losses==1);
        }
    }
    puts("PASS: NB and K20A2 paired traces, varied offsets, missing cam and rollover");
}
static void compression_tests(void){
    decoder d;
    trig_settings cfg={.crank=D1,.home=D2,.missing=255,.teeth=140};
    assert(!trigger_setup(&d,cfg));
    for(unsigned m=1;m<=3;m++){
        unsigned n=m==1?36:60;
        cfg.extra=m*256+n;
        for(unsigned start=0;start<n-m;start++){
            uint32_t t=UINT_MAX-16000;
            assert(trigger_setup(&d,cfg));
            for(unsigned i=0;i<8*(n-m);i++){
                unsigned k=(start+i)%(n-m);
                t+=k==0?(m+1)*1000:k==1?800:k==n-m-1?1200:1000;
                trigger_edge(&d,t,false);
                if(k==0 && (start+i)/(n-m)%2==0)trigger_edge(&d,t+200,true);
                if(i>5*(n-m)){
                    assert(d.report.sync && d.report.phase && d.report.rpm==(60000+n/2)/n);
                    assert(d.report.tooth==(k+n-m-1)%(n-m));
                }
            }
            trigger_tick(&d,t+600000);
            assert(!d.report.sync && !d.report.rpm && d.report.losses==1);
        }
        assert(trigger_setup(&d,cfg));
        for(unsigned i=0;i<500;i++){
            trigger_edge(&d,1000*i+(i%2)*100,false);
            assert(!d.report.sync);
        }
    }
    puts("PASS: high compression 36-1, 60-2, 60-3, deferred Home, rollover, dropout");
}
static void logger_tests(void){
    // Recorded long interval positions, in 36 nominal pitches, after reference.
    const unsigned cam[]={25,235,445,1225,2425,2635,3625,3835,4045,4825,5035,6025};
    for(unsigned id=141;id<=143;id++){
        trig_settings cfg={.crank=D1,.missing=255,.teeth=id};
        decoder d;
        if(id==143){assert(!trigger_setup(&d,cfg));cfg.home=D2;}
        for(unsigned input=141;input<=143;input++){
            assert(trigger_setup(&d,cfg));
            for(unsigned lap=0;lap<6;lap++){
                unsigned j=0;
                for(unsigned tooth=0;tooth<72;tooth++){
                    unsigned k=tooth%36;
                    bool skip=input==141?(k==1||k==2||k==4||k==5||k==19||k==20):
                        input==142?(k==1||k==2||k==14||k==26):
                        (k==1||k==2||k==20||k==21);
                    uint32_t t=UINT_MAX-20000+lap*72000;
                    if(!skip)trigger_edge(&d,t+tooth*1000,false);
                    while(j<12 && cam[j]/100==tooth){
                        if(id==143)trigger_edge(&d,t+10*cam[j],true);
                        j++;
                    }
                    if(input!=id)assert(!d.report.sync);
                }
            }
            if(input==id){
                assert(d.report.sync && d.report.rpm==1667 && d.report.phase==(id==143));
                trigger_tick(&d,1000000);
                assert(!d.report.sync && !d.report.phase);
            }
        }
    }
    puts("PASS: RX8, 3A92, Wrangler paired logger geometry and cross rejection");
}
static void check_split(void) {
    for(unsigned id=144;id<=147;id++){
        unsigned n=id==144?4:id==145?7:5, pitch=36000/(n-1);
        bool before=id==144 || id==147;
        decoder d;
        trig_settings cfg={.crank=D1,.teeth=id,.missing=255,.home=D2};
        assert(!trigger_setup(&d,cfg));
        cfg.home=0;
        for(unsigned start=0;start<n;start++) for(unsigned mode=0;mode<4;mode++){
            uint32_t t=UINT_MAX-9000;
            assert(trigger_setup(&d,cfg));
            trigger_edge(&d,t,false);
            unsigned gap=pitch/(mode==1?2:mode==2?30:4);
            for(unsigned k=0;k<4*n;k++){
                unsigned j=(k+start)%n;
                unsigned dt=j==0?(before?pitch-gap:gap):j==1?(before?gap:pitch-gap):pitch;
                if(mode==3) dt=pitch;
                t+=dt;
                trigger_edge(&d,t,false);
                assert(!d.report.phase);
                if(k+1<2*n || mode!=0) assert(!d.report.sync);
            }
            if(mode==0){
                assert(d.report.sync && d.report.rpm==1667);
                trigger_edge(&d,t+50,false);
                assert(!d.report.sync);
            }
        }
    }
}
static void mira_renix(void) {
    const unsigned dt[][5]={{21000,24000,24000,3000,0},{18000,18000,18000,12960,5040},{18000,18000,18000,15000,3000}};
    decoder d;
    for(unsigned m=0;m<2;m++)for(unsigned input=0;input<3;input++){
        unsigned n=input?5:4;
        for(unsigned start=0;start<n;start++){
            trig_settings cfg={.crank=D1,.teeth=m?148:6,.missing=255};
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-100;
            trigger_edge(&d,t,false);
            for(unsigned k=0;k<4*n;k++){
                t+=dt[input][(k+start)%n];
                trigger_edge(&d,t,false);
                if(input!=m || k+1<2*n)assert(!d.report.sync && !d.report.phase);
            }
            if(input==m)assert(d.report.sync && d.report.phase && d.report.rpm==1667);
            trigger_tick(&d,t+600000);
            assert(!d.report.phase && !d.report.sync);
        }
    }
    trig_settings cfg={.teeth=149,.missing=255,.crank=D1,.home=D2};
    assert(!trigger_setup(&d,cfg));
    cfg.crank=VR1;cfg.home=0;assert(!trigger_setup(&d,cfg));
    cfg.home=D1;assert(trigger_setup(&d,cfg));
    uint32_t t=0;
    trigger_edge(&d,t,false);
    for(unsigned i=0;i<16;i++){
        if(i==4 || i==8)trigger_edge(&d,t+500,true);
        for(unsigned j=0;j<20;j++){
            t+=(j==0 || j==19)?2000:1000;
            trigger_edge(&d,t,false);
        }
        if(i<8 || i>=13)assert(!d.report.phase);
        if(i==9)assert(d.report.sync && d.report.phase && d.report.rpm==1364);
    }
    puts("PASS: Mira cam variants, Renix VR and Home loss");
}
static void logger_variants(void){
    decoder d;
    for(unsigned id=151;id<=153;id++)for(unsigned bad=0;bad<2;bad++){
        trig_settings cfg={.crank=D1,.teeth=id,.missing=255};
        if(id!=153){assert(!trigger_setup(&d,cfg));cfg.home=D2;}
        assert(trigger_setup(&d,cfg));
        uint32_t t=UINT_MAX-30000;
        trigger_edge(&d,t,false);
        for(unsigned lap=0;lap<6;lap++){
            if(id!=153 && lap<4)trigger_edge(&d,t+100,true);
            unsigned reps=id==151?6:id==152?4:2;
            for(unsigned k=0;k<reps;k++){
                unsigned count=id==151?20:id==152?3:9;
                for(unsigned j=0;j<count;j++){
                    unsigned dt;
                    if(id==151)dt=j>=2?600:bad?1200:j?800:1600;
                    else if(id==152)dt=bad?(j==0?320:j==1?550:930):(j==0?278:j==1?651:871);
                    else dt=j>=2?450:bad?(j?65:385):(j?385:65);
                    t+=dt*10;
                    trigger_edge(&d,t,false);
                    if(bad)assert(!d.report.sync && !d.report.phase);
                }
            }
            if(lap==3 && !bad){
                assert(d.report.sync && d.report.phase==(id!=153));
                assert(d.report.rpm==(id==151?152:1667));
            }
        }
        if(id!=153)assert(!d.report.phase);
    }
    puts("PASS: Renix, early EJ25, Rover, rejecting alternate intervals");
}
static void primary_only(void){
    decoder d;
    for(unsigned id=154;id<=157;id++){
        trig_settings cfg={.crank=VR1,.home=D2,.teeth=id,.missing=255};
        assert(!trigger_setup(&d,cfg));
        cfg.home=0;
        if(id==154){
            cfg.crank=D1;assert(!trigger_setup(&d,cfg));cfg.crank=VR1;
        }
        unsigned n=id==154?4:id==155?37:id==156?16:10;
        for(unsigned start=0;start<n;start++)for(unsigned bad=0;bad<2;bad++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-8000;
            trigger_edge(&d,t,false);
            for(unsigned k=0;k<6*n;k++){
                unsigned j=(start+k)%n,dt=1000;
                if(id==154)dt=j==3?(bad?12000:11130):(bad?2000:2290);
                if(id==155 && j>=35)dt=bad?1000:500;
                if(id==156 && (bad?((start+k)%32==21 || (start+k)%32==31):j==15))dt=3000;
                if(id==157 && j==9)dt=bad?2000:3000;
                t+=dt;
                trigger_edge(&d,t,false);
                assert(!d.report.phase);
                if(bad || k+1<2*n)assert(!d.report.rpm);
            }
            if(!bad){
                assert(d.report.rpm==1667 && d.report.sync==(id==155));
                trigger_tick(&d,t+600000);
                assert(!d.report.rpm && !d.report.sync);
            }
        }
    }
    puts("PASS: YJ VR, OM501, Tiida, VQ35 primary patterns and alternate rejection");
}
static void scope_primary(void){
    decoder d;
    for(unsigned id=158;id<=161;id++){
        trig_settings cfg={.crank=D1,.home=D2,.teeth=id,.missing=255};
        assert(!trigger_setup(&d,cfg));cfg.home=0;
        unsigned n=id==161?4:2;
        assert(pattern_edges(cfg)==(id==161?1:3));
        for(unsigned start=0;start<n;start++)for(unsigned bad=0;bad<3;bad++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-5500;
            trigger_sample(&d,t,false,id!=161 && ((start==1)^(id==159)^(bad==1)));
            for(unsigned k=0;k<5*n;k++){
                unsigned j=(start+k)%n;
                unsigned dt=id==160?(j?7040:4960):(j?10080:7920);
                bool falling=(j==0)^(id==159)^(bad==1);
                if(id==161){
                    unsigned gap=bad==2?3000:1080;
                    dt=j>=2?12000:((j==0)^(bad==1))?gap:12000-gap;
                    falling=false;
                }else if(bad==2)dt=id==160?6000:9000;
                t+=dt;
                trigger_sample(&d,t,false,falling);
                assert(!d.report.phase);
                if(bad || k+1<2*n)assert(!d.report.rpm);
            }
            if(!bad){
                assert(d.report.rpm==1667 && d.report.sync==(id==161));
                trigger_sample(&d,t+50,false,false);
                assert(!d.report.rpm && !d.report.sync);
            }
        }
    }
    puts("PASS: Mitsubishi polarity, 6G72 duty and VQ30 split");
}
static void gm_suzuki(void){
    const int delta[]={0,0,0,0,-1,0,0,0,0,1,-1,0,0,1,0,-1,0,1,0,0,-1,1,-1,1};
    decoder d;
    for(unsigned id=162;id<=165;id++){
        trig_settings cfg={.crank=D1,.home=id==162?0:D2,.teeth=id,.missing=255};
        assert(!trigger_setup(&d,cfg));
        cfg.home=id==162?D2:0;
        unsigned n=id<164?24:9;
        for(unsigned start=0;start<n;start++)for(unsigned variant=0;variant<3;variant++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-2400;
            trigger_edge(&d,t,false);
            for(unsigned lap=0;lap<12;lap++){
                if(id==162 && (lap==4 || lap==6))trigger_edge(&d,t+200,true);
                for(unsigned k=0;k<n;k++){
                    unsigned j=(start+k)%n;
                    int step=variant==0?500:900;
                    if(variant==2 && j==4)step=500;
                    unsigned split=variant==2?1400:(id==164?800:2250);
                    unsigned dt=n==24?(unsigned)(1500+delta[j]*step):j==0?split:j==1?4500-split:4500;
                    t+=dt;
                    trigger_edge(&d,t,false);
                    if(variant==2)assert(!d.report.sync && !d.report.rpm);
                }
                if(lap==6 && variant!=2){
                    assert(d.report.sync && d.report.rpm==1667);
                    assert(d.report.phase==(id==162));
                }
            }
            assert(!d.report.phase);
            trigger_tick(&d,t+600000);
            assert(!d.report.sync && !d.report.rpm);
        }
    }
    puts("PASS: LS variants and mixed rejection, Home loss, LT5 and GSX1400");
}
static void kr_dsm_yh6(void){
    decoder d;
    trig_settings cfg={.crank=D1,.teeth=166,.missing=255};
    assert(!trigger_setup(&d,cfg));cfg.home=D2;
    for(unsigned bad=0;bad<2;bad++){
        assert(trigger_setup(&d,cfg));
        uint32_t t=UINT_MAX-55000;
        for(unsigned lap=0;lap<8;lap++){
            for(unsigned k=0;k<72;k++){
                unsigned p=k%36;
                if(p!=12 && p!=13 && p!=30 && p!=31 && p!=33 && p!=34)
                    trigger_edge(&d,t,false);
                if(lap<6 && (k==0 || k==(bad?12:18) || k==24 || k==48))
                    trigger_edge(&d,t+440,true);
                t+=1000;
            }
            if(lap==5)assert(d.report.rpm==1667 && d.report.phase==!bad);
        }
        assert(!d.report.phase);
    }
    const unsigned dt[][8]={{7500,2100,2000,11900,2000,2000,2000,6500},
                             {7000,3500,13500,7000,17000,7000,17000}};
    for(unsigned m=0;m<2;m++){
        cfg.teeth=m?169:167;cfg.home=D2;
        assert(!trigger_setup(&d,cfg));cfg.home=0;
        unsigned n=8-m;
        for(unsigned start=0;start<n;start++)for(unsigned bad=0;bad<2;bad++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-15000;
            trigger_edge(&d,t,false);
            for(unsigned k=0;k<5*n;k++){
                t+=dt[m][(start+k)%n];
                trigger_edge(&d,t,false);
                if(bad && k%n==1)trigger_edge(&d,t+400,false);
            }
            assert(d.report.sync==!bad && d.report.phase==(m && !bad));
            if(!bad)assert(d.report.rpm==1667);
            trigger_tick(&d,t+600000);assert(!d.report.sync && !d.report.phase);
        }
    }
    puts("PASS: 1KRVET paired tracks, DSM crank, K6A-YH6 and dropout");
}
static void primary_candidates(void){
    const unsigned viper[]={5500,9300,3200},width[]={1400,400,2400,400,3400,400,4400,400};
    const unsigned suzuki[]={4000,14000,18000,18000,18000};
    for(unsigned id=170;id<=173;id++){
        decoder d;
        trig_settings cfg={.crank=D1,.home=D2,.teeth=id,.missing=255};
        assert(!trigger_setup(&d,cfg));cfg.home=0;
        assert(pattern_edges(cfg)==(id==172?3:1));
        for(unsigned bad=0;bad<2;bad++){
            unsigned n=id==170?(bad?31:32):id==171?3:id==172?16:5;
            for(unsigned start=0;start<n;start++){
                assert(trigger_setup(&d,cfg));
                uint32_t t=UINT_MAX-15000;
                trigger_sample(&d,t,false,id==172 && start%2);
                for(unsigned k=0;k<5*n;k++){
                    unsigned j=(start+k)%n,dt;
                    if(id==170)dt=bad?((j==13||j==30)?3500:1000):(j==15?2500:j==31?3500:1000);
                    else if(id==171)dt=bad?6000:viper[j];
                    else if(id==172){
                        unsigned w=bad?400:width[j/2];
                        dt=j%2?9000-w:w;
                    }else dt=bad?14400:suzuki[j];
                    t+=dt;
                    trigger_sample(&d,t,false,id==172 && j%2==0);
                    if(bad || k+1<2*n)assert(!d.report.rpm && !d.report.sync && !d.report.phase);
                }
                if(!bad){
                    assert(d.report.rpm==1667 && d.report.sync==(id!=171) && d.report.phase==(id>=172));
                    trigger_tick(&d,t+600000);
                    assert(!d.report.rpm && !d.report.sync && !d.report.phase);
                }
            }
        }
    }
    puts("PASS: NGC, Viper, LT1 low track, G13B and alternate rejection");
}
static void relative_phase(void){
    static const unsigned crank[][10]={
        {0,150,600,1200,1800,2400,3000},
        {0,225,450,900,1350,1800,2250,2700,3150},
        {0,110,1200,2400},
        {0,100,200,300,400,500,600,700,800,1100}};
    static const unsigned cam[][21]={{0},{0},
        {0,180,360,1260,1440,1620,1800,1980,2160,2480,3620,3800,3980,4160,4780,4960,5140,5320,5500,5980,6160},
        {0,2400,3600,4000,4800,5200}};
    const unsigned counts[]={7,9,4,10},marks[]={1,1,21,6};
    for(unsigned m=0;m<4;m++){
        decoder d;
        trig_settings cfg={.crank=D1,.teeth=174+m,.missing=255};
        assert(!trigger_setup(&d,cfg));cfg.home=D1;
        assert(!trigger_setup(&d,cfg));cfg.home=D2;
        unsigned n=counts[m],span=m==3?1200:3600;
        for(unsigned fault=0;fault<4;fault++)for(unsigned shift=13;shift<700;shift+=200){
            assert(trigger_setup(&d,cfg));
            uint32_t base=UINT_MAX-40000;
            for(unsigned lap=0;lap<12;lap++){
                unsigned angles[60]={0};
                for(unsigned a=0;a<7200;a++){
                    unsigned i=0;
                    while(i<n && crank[m][i]!=a%span)i++;
                    if(i<n){
                        trigger_edge(&d,base+a*10,false);
                        if(lap==5 && !fault){
                            assert(d.report.phase && d.report.rpm==1667);
                            unsigned index=(a/span)*n+i;
                            angles[index]=d.report.angle10;
                            if(a>=3600)assert((angles[index-n*3600/span]+3600)%7200==angles[index]);
                        }
                    }
                    if(lap==6 || lap==7)continue;
                    for(unsigned j=0;j<marks[m];j++){
                        if(a!=(cam[m][j]+shift)%7200)continue;
                        if(lap<5 && fault==1)continue;
                        if(lap<5 && fault==2 && j==0)continue;
                        trigger_edge(&d,base+a*10,true);
                        if(lap<5 && fault==3 && !j)trigger_edge(&d,base+a*10+5,true);
                    }
                    if(lap<1 || (fault && lap<5))assert(!d.report.phase);
                }
                if(lap==7)assert(!d.report.phase);
                base+=72000;
            }
            assert(d.report.phase && d.report.sync);
            trigger_tick(&d,base+600000);assert(!d.report.phase && !d.report.sync);
        }
    }
    puts("PASS: Lotus GSX VQ30 VQ35 phase, dropout, re-lock and angle halves");
}
static void phase_edges(void){
    static const unsigned yj[]={0,230,460,690};
    static const unsigned om[]={0,200,600,1200,1800,2400,3000,3600,4200,4800,5400,6000,6600};
    static const unsigned m42[]={0,1800,3600,4500};
    static const unsigned v6[]={0,1050,1650,2250,3550,4150,5250,5850};
    for(unsigned id=178;id<=182;id++){
        trig_settings cfg={.crank=id==178?VR1:D1,.teeth=id,.missing=255};
        decoder d;
        assert(!trigger_setup(&d,cfg));
        if(id==178){cfg.home=VR2;assert(!trigger_setup(&d,cfg));}
        cfg.home=D2;
        unsigned n=id==178?1:id==179?13:id==182?8:4;
        const unsigned *cam=id==178?yj:id==179?om:id==182?v6:m42;
        for(unsigned shift=13;shift<500;shift+=100)for(unsigned fault=0;fault<3;fault++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-15000;
            for(unsigned lap=0;lap<12;lap++){
                unsigned first=0;
                for(unsigned a=0;a<7200;a++){
                    unsigned p=a%(id==182?1200:1800);
                    bool edge=id==178?(p==0 || p==230 || p==460 || p==690):
                        id==179?(a%100==0 || a%3600==3550):(p==0 || p==(id==182?500:800));
                    if(edge){
                        trigger_sample(&d,t,false,id>=180 && ((p!=0)^(id==181)));
                        if(lap==5 && !fault){
                            assert(d.report.phase && d.report.rpm==1667);
                            if(a==0)first=d.report.angle10;
                            if(a==3600)assert(d.report.angle10==(first+3600)%7200);
                        }
                    }
                    if(lap!=6 && lap!=7)for(unsigned j=0;j<n;j++){
                        if(a!=(cam[j]+shift)%7200)continue;
                        if(lap<5 && fault==1 && !j)continue;
                        bool fall=id==178 || (id>=180 && j%2);
                        if(lap<5 && fault==2 && !j)fall=!fall;
                        trigger_sample(&d,t,true,fall);
                    }
                    if(lap==0 || (lap<5 && fault))assert(!d.report.phase);
                    t+=10;
                }
                if(lap==7)assert(!d.report.phase);
            }
            assert(d.report.phase && d.report.sync);
            trigger_tick(&d,t+600000);assert(!d.report.phase && !d.report.rpm);
        }
    }
    puts("PASS: YJ OM501 M42 M42-inverted 6G72 phase edges, loss, re-lock");
}
static void viper_gen1(void){
    const unsigned dt[]={5500,9300,3200};
    decoder d;
    trig_settings cfg={.crank=D1,.teeth=186,.missing=255};
    assert(!trigger_setup(&d,cfg));
    cfg.home=VR1;assert(!trigger_setup(&d,cfg));
    cfg.home=D2;
    for(unsigned slot=0;slot<12;slot++)for(unsigned fault=0;fault<4;fault++){
        assert(trigger_setup(&d,cfg));
        uint32_t t=UINT_MAX-15000;
        unsigned base=0;
        for(unsigned lap=0;lap<12;lap++){
            for(unsigned j=0;j<12;j++){
                trigger_sample(&d,t,false,false);
                if(lap==5 && !fault){
                    assert(d.report.phase && d.report.rpm==1667);
                    if(!j)base=d.report.angle10;
                    if(j%3==0)assert(d.report.angle10==(base+j*600)%7200);
                }
                if(lap!=6 && lap!=7 && j==slot && !(lap<5 && fault==1)){
                    trigger_sample(&d,t+500,true,!(lap<5 && fault==2));
                    if(lap<5 && fault==3)trigger_sample(&d,t+1000,true,true);
                }
                if(!lap || (lap<5 && fault))assert(!d.report.phase);
                t+=dt[j%3];
            }
            if(lap==7)assert(!d.report.phase);
        }
        assert(d.report.phase && d.report.sync);
    }
    puts("PASS: Viper Gen1 12 slots, polarity, missing and extra Home, recovery");
}
static void paired_loggers(void){
    static const unsigned cam[][10]={
        {0,230,2400,4800},
        {0,1990,2490,3190,4390,5990,6690},
        {0,1850,2340,2660,3620,4110,4430,4750,5400,5890}};
    const unsigned counts[]={4,7,10};
    for(unsigned m=0;m<3;m++){
        decoder d;
        trig_settings cfg={.crank=D1,.teeth=183+m,.missing=255};
        assert(!trigger_setup(&d,cfg));cfg.home=D2;
        for(unsigned shift=15;shift<500;shift+=100)for(unsigned fault=0;fault<4;fault++){
            assert(trigger_setup(&d,cfg));
            uint32_t t=UINT_MAX-15000;
            for(unsigned lap=0;lap<12;lap++){
                unsigned first=0;
                for(unsigned a=0;a<7200;a++){
                    unsigned p=(a/100)%36;
                    bool skip=m==2?(p%18==9 || p%18==10):(p==1 || p==2 || p==14 || p==26);
                    if(a%100==0 && !skip){
                        trigger_edge(&d,t,false);
                        if(lap==5 && !fault){
                            assert(d.report.phase && d.report.rpm==1667);
                            if(a==0)first=d.report.angle10;
                            if(a==3600)assert(d.report.angle10==(first+3600)%7200);
                        }
                    }
                    if(lap!=6 && lap!=7)for(unsigned j=0;j<counts[m];j++){
                        if(a!=cam[m][j]+shift)continue;
                        if(lap<5 && fault==1 && !j)continue;
                        if(lap<5 && fault==2 && j==1)continue;
                        trigger_edge(&d,t,true);
                        if(lap<5 && fault==3 && !j)trigger_edge(&d,t+5,true);
                    }
                    if(lap==0 || (lap<5 && fault))assert(!d.report.phase);
                    if(lap==6 && a==3400)assert(!d.report.phase);
                    t+=10;
                }
            }
            assert(d.report.phase && d.report.sync);
            trigger_tick(&d,t+600000);assert(!d.report.phase && !d.report.rpm);
        }
    }
    puts("PASS: 3A92 6G75 Tiida relative phase and Home timeout");
}
int main(void) {
    primary_loggers();
    reference_polarities();
    reference_edges();
    viper_gen1();
    paired_loggers();
    phase_edges();
    relative_phase();
    primary_candidates();
    kr_dsm_yh6();
    gm_suzuki();
    scope_primary();
    primary_only();
    logger_variants();
    mira_renix();
    check_split();
    compression_tests();
    logger_tests();
    symmetry_tests();
    paired_tests();
    multi_tests();
    alternating();
    check_more();
    check_special();
    check_tdc();
    check_all();
    check_wheels();
    decoder d;
    trig_settings cfg=proteus_default_trigger();
    assert(cfg.crank==D1 && cfg.home==OFF && !cfg.teeth);
    assert(trigger_setup(&d,cfg));
    uint32_t t=UINT32_MAX-90000;
    for(int i=0;i<100;i++) trigger_edge(&d,t+=1000,false);
    assert(d.report.monitor && d.report.edges==100 && !d.report.rpm && !d.report.sync);
    cfg.teeth=60; cfg.missing=2;
    assert(trigger_setup(&d,cfg));
    t=UINT32_MAX-75000;
    rev(&d,&t,1000,false);rev(&d,&t,1000,false);
    assert(!d.report.sync);
    rev(&d,&t,1000,false);
    assert(d.report.sync && !d.report.phase && d.report.rpm==1000 && d.report.period==60000);
    trigger_edge(&d,t+5,false);
    assert(d.report.noise==1 && d.report.sync);
    trigger_edge(&d,t+=1000,false);
    assert(!d.report.sync && d.report.losses==1 && d.report.fault==TR_COUNT);
    for(int i=0;i<3;i++) rev(&d,&t,500,false);
    assert(d.report.rpm==2000);
    trigger_tick(&d,t+500001);
    assert(!d.report.rpm && !d.report.sync && d.report.fault==TR_TIMEOUT);
    cfg=(trig_settings){.crank=VR1,.home=VR2,.teeth=36,.missing=1};
    assert(trigger_setup(&d,cfg));
    for(int i=0;i<4;i++) rev(&d,&t,500,i%2);
    assert(d.report.sync && d.report.phase && d.report.rpm==3333);
    rev(&d,&t,500,false);rev(&d,&t,500,false);
    assert(!d.report.phase && !d.report.sync && d.report.losses==1);
    cfg.home=OFF;cfg.cam_wheel=true;
    assert(trigger_setup(&d,cfg));
    for(int i=0;i<3;i++) rev(&d,&t,1000,false);
    assert(d.report.phase && d.report.rpm==3333);
    cfg=(trig_settings){.crank=D1,.home=D2,.teeth=12};
    assert(trigger_setup(&d,cfg));
    trigger_edge(&d,t,false);
    for(int i=0;i<25;i++){
        if(i%24==0)trigger_edge(&d,t+500,true);
        trigger_edge(&d,t+=1000,false);
    }
    assert(d.report.sync && d.report.phase && d.report.rpm==5000);
    trigger_drop(&d,TR_OVERFLOW);
    assert(!d.report.sync && !d.report.phase && !d.report.rpm);
    cfg.home=D1;
    assert(!trigger_setup(&d,cfg));
    cfg.home=OFF;
    assert(!trigger_setup(&d,cfg));
    recovery_summary();
    puts("PASS: Proteus D1 monitor, 60-2, 36-1, cam wheel, even wheel, home, timeout, lost sync, rollover");
}
