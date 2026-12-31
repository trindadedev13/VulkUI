#include <stdio.h>
#include <vulkui/app.h>
static int glass(VulkUIApp *app, void *data){
  VulkUI *ui=vulkui_open(app,&(VulkUIAppConfig){.title="Blur"}); bool was=false; int n=0; double t0=0;
  while(vulkui_next_frame(app)){ const VulkUIFrame*f=vulkui_current_frame(ui); VulkUIRect all={0,0,f->width,f->height};
    if(!t0)t0=f->time; double t=f->time-t0;
    bool b=vulkui_window_blur(app,t>9?0:14,28);
    if(b!=was||!n)printf("blur %d at %.1f\n",b,t); was=b;
    if(n==0)n=1; if(n==1&&t>5){n=2;vulkui_window_resize(app,400,120);}
    vulkui_draw_rect(ui,all,vulkui_dp(ui,28),vulkui_with_alpha(vulkui_rgb(0xffffff),b?0.3f:t>9?0.3f:1));
    vulkui_animate_after(ui,0.1f);} return 0;}
int vulkui_main(VulkUIApp *app){ setvbuf(stdout,0,_IOLBF,0);
  VulkUI *ui=vulkui_open(app,&(VulkUIAppConfig){.title="Main",.width=600,.height=500}); bool o=false;
  while(vulkui_next_frame(app)){ const VulkUIFrame*f=vulkui_current_frame(ui);
    for(int i=0;i*16<f->height;i++)vulkui_draw_rect(ui,(VulkUIRect){0,(float)i*16,f->width,8},0,vulkui_rgb(i%2?0xff2020:0x2040ff));
    if(!o&&f->time>2){o=true;vulkui_window_open(app,1,&(VulkUIWindow){.run=glass,.x=150,.y=150,.width=300,.height=220,.transparent=true,.frameless=true,.on_top=true,.blur=true});}
    vulkui_animate_after(ui,0.5f);} return 0;}
