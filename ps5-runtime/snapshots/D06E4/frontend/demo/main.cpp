#include "daytona_input.hpp"
#include "daytona_menu_bitmap.hpp"
#include "daytona_audio_mix.hpp"
#include "../daytona_audio_probe.h"
#include "ps5_native_audio.hpp"
#include <memory>
#include "daytona_nv.hpp"
#include "../daytona_fp.hpp"
#include "ps5_platform.hpp"
#include "../platform/ps5_wheel.hpp"
#include "daytona_vulkan_capture.hpp"
#include "daytona_vulkan_consumer.h"
#include "frame_packet.hpp"
#include "runtime/game_loop.h"
#include "runtime/rom_import.h"
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <utility>
#include <cstdint>
#include <limits>
#include <vector>
#include "daytona_runtime.hpp"
#include <cstdlib>
#include "ps5platform/heap.h"
extern "C" { unsigned daytona_output_requested=0,daytona_output_mask=1,daytona_output_active=0,daytona_linear_available=0,daytona_active_filter=0; }
namespace {
using U64=unsigned long long;
struct RunReport {
 daytona_polish::Settings startup_settings{};daytona_polish::Load startup_load=daytona_polish::Load::missing;unsigned requested_output=0,requested_filter=0;
 uint64_t frames=0,elapsed=0,fast=0,sdl=0,first_hash=0,first_ins=0,last_hash=0,last_ins=0,changed=0,nv_saves=0;
 uint64_t mixed=0,clipped=0,nonfinite=0;
 uint64_t pauses=0,paused_ms=0,settings_saves=0;
 unsigned settings_load=0,display=0,sensitivity=100,volume=100,muted=0;
 unsigned widescreen_3d=1,wide_background_2d=1,stretch_to_fill=0,logical_width=662,display_changes=0,internal_scale=5;
 unsigned skew=0,peak=0;
 bool nv_loaded=false,nv_seeded=false,first_valid=false;
 DaytonaVulkanStats vulkan{};
 ps5::audio::StreamStats audio{};
 const char* stage="PLATFORM";
 const char* status="ERROR";
 char error[128]{};
};
bool ieee(){auto s=fp_probe::read_state();return (s.mxcsr&0xffc0)==0x1f80 && s.x87==0x037f;}
void require(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
void begin(RunReport& r,const char* stage){r.stage=stage;fp_probe::normalize();require(ieee(),"IEEE CONTROL STATE BEFORE STAGE");}
struct ps5_heap_stats sdk_heap_snapshot(){struct ps5_heap_stats h{};ps5_heap_stats(&h);return h;}
void check_heap(){const auto h=sdk_heap_snapshot();require(h.range_base!=0 && h.libc_fallbacks==0,"SDK HEAP UNAVAILABLE OR LIBC FALLBACK");}
void checked(){require(ieee(),"IEEE CONTROL STATE CHANGED");check_heap();}
void verify_heap_start(){void* p=std::malloc(64);const bool owned=p && ps5_heap_owns(p);std::free(p);require(owned,"SDK HEAP WRAPPED MALLOC OWNERSHIP FAILED");check_heap();}
const char* rom_path(){for(const char* p:{"/app0/roms/daytona93.zip","/data/homebrew/PPSA98638/roms/daytona93.zip"}){if(auto* f=std::fopen(p,"rb")){std::fclose(f);return p;}}throw std::runtime_error("MISSING ROMS/DAYTONA93.ZIP");}
// Called after game/audio/controller/Vulkan destruction AND platform shutdown. No periodic disk I/O.
bool write_report(const RunReport& r) {
 const char* path="/data/homebrew/PPSA98638/daytona-runtime-last.txt";
 const char* temp="/data/homebrew/PPSA98638/daytona-runtime-last.txt.tmp";
 const auto heap=sdk_heap_snapshot();
 const auto probe=daytona_probe_snapshot();
 const auto fp=fp_probe::read_state();
 auto* f=std::fopen(temp,"wb");if(!f)return false;
 const int n=std::fprintf(f,
  "schema=D06BC2-VULKAN-POLISH-1\nstatus=%s\nstage=%s\nerror=%s\n"
  "frames=%llu\nelapsed_ms=%llu\nfast=%llu\nsdl=%llu\nfirst_valid=%u\nfirst_ins=%llu\nfirst_hash=%016llX\nlast_ins=%llu\nlast_hash=%016llX\nchanged_checkpoints=%llu\n"
  "renderer=vulkan\nvulkan_presented=%u\nvulkan_image_mask=%u\nvulkan_last_readback_frame=%u\nvulkan_last_nonblack=%u\nvulkan_gpu_uncertain=%u\nfingerprint_policy=%d\n"
  "eeprom_loaded=%u\neeprom_seeded=%u\neeprom_saves=%llu\n"
  "menu_presented=%u\npauses=%llu\npaused_ms=%llu\nsettings_load=%u\nsettings_saves=%llu\ndisplay_mode=%u\nsteering_sensitivity=%u\nvolume=%u\nmuted=%u\nwidescreen_3d=%u\nwide_background_2d=%u\nstretch_to_fill=%u\nlogical_width=%u\ndisplay_changes=%u\ninternal_scale=%u\noutput_requested=%u\noutput_startup_requested=%u\noutput_active=%u\noutput_mask=%u\nfilter_requested=%u\nfilter_active=%u\nlinear_available=%u\n"
  "mix=%llu\nout=%llu\nqmax=%u\nunderruns=%llu\ndropped=%llu\nsilence=%llu\naudio_errors=%llu\nskew=%u\npeak=%u\nclipped=%llu\nnonfinite=%llu\n"
  "reads=%llu\nshort_reads=%llu\nmissing_frames=%llu\nreal_frames=%llu\ndevice_calls=%llu\ndevice_errors=%llu\nwrites=%llu\nanomalies=%llu\n"
  "heap_backend=c2e_sdk\nheap_range_base=%016llX\nheap_range_bytes=%llu\nheap_mapped_bytes=%llu\nheap_peak_mapped_bytes=%llu\nheap_segments=%u\nheap_arenas=%u\nheap_libc_fallbacks=%llu\nmxcsr=%04X\nx87=%04X\n",
  r.status,r.stage,r.error,U64(r.frames),U64(r.elapsed),U64(r.fast),U64(r.sdl),unsigned(r.first_valid),U64(r.first_ins),U64(r.first_hash),U64(r.last_ins),U64(r.last_hash),U64(r.changed),
  r.vulkan.presented,r.vulkan.image_mask,r.vulkan.last_readback_frame,r.vulkan.last_nonblack,r.vulkan.gpu_uncertain,daytona_live_packet_fingerprints_enabled(),
  unsigned(r.nv_loaded),unsigned(r.nv_seeded),U64(r.nv_saves),r.vulkan.menu_presented,U64(r.pauses),U64(r.paused_ms),r.settings_load,U64(r.settings_saves),r.display,r.sensitivity,r.volume,r.muted,r.widescreen_3d,r.wide_background_2d,r.stretch_to_fill,r.logical_width,r.display_changes,r.internal_scale,r.requested_output,daytona_output_requested,daytona_output_active,daytona_output_mask,r.requested_filter,daytona_active_filter,daytona_linear_available,U64(r.mixed),U64(r.audio.accepted),r.audio.peak_queue,U64(r.audio.underruns),U64(r.audio.dropped),U64(r.audio.silence),U64(r.audio.errors),r.skew,r.peak,U64(r.clipped),U64(r.nonfinite),
  U64(probe.reads),U64(probe.short_reads),U64(probe.missing_frames),U64(probe.real_frames),U64(probe.device_calls),U64(probe.device_errors),U64(probe.writes),U64(probe.anomalies),
  U64(heap.range_base),U64(heap.range_bytes),U64(heap.mapped_bytes),U64(heap.peak_bytes),heap.segments,heap.arenas,U64(heap.libc_fallbacks),unsigned(fp.mxcsr),unsigned(fp.x87));
 const int flush=std::fflush(f),closed=std::fclose(f);
 if(n<0||flush!=0||closed!=0||std::rename(temp,path)!=0){std::remove(temp);return false;}
 return true;
}
void run(RunReport& r,DaytonaVulkanSubmit submit,DaytonaVulkanMenu show_menu,void* submit_context){
 begin(r,"SDL TIMER INIT");require(ps5::initialize(),"SDL TIMER INITIALIZATION FAILED");
 checked();
 const std::string settings_path="/data/homebrew/PPSA98638/daytona-settings.bin";
 auto settings=r.startup_settings;const auto load=r.startup_load;
 r.settings_load=static_cast<unsigned>(load);
 bool settings_warning=load==daytona_polish::Load::invalid||load==daytona_polish::Load::io_error;
 auto report_settings=[&](){r.display=daytona_polish::presentation_mode(settings);r.sensitivity=settings.sensitivity;r.volume=settings.volume;r.muted=settings.muted;r.widescreen_3d=settings.widescreen_3d;r.wide_background_2d=settings.wide_background_2d;r.stretch_to_fill=settings.stretch_to_fill;r.logical_width=daytona_polish::logical_width(settings);r.internal_scale=settings.scale;r.requested_output=settings.output;r.requested_filter=settings.linear;};report_settings();
 begin(r,"ROM IMPORT");require(std::strcmp(rt::rom_set_name(),"daytona93")==0,"UNEXPECTED ENGINE ROM SET");
 auto images=rt::import_rom_set(rom_path());require(!images.program.empty()&&!images.main_data.empty()&&!images.sound_program.empty(),"EMPTY REQUIRED ROM IMAGE");checked();
 begin(r,"ENGINE CONSTRUCTION");
 // C2E uses heap ownership to avoid adding a large stack frame inside the Vulkan callback.
 auto game_owner=std::make_unique<rt::GameLoop>(std::move(images),true);
 auto& game=*game_owner;
 const std::string nvpath="/data/homebrew/PPSA98638/daytona93-arcade-eeprom.bin";
 auto& io=game.board().io();
 r.nv_loaded=daytona_nv::load_or_seed(nvpath,io.eeprom);
  r.nv_seeded=!r.nv_loaded;if(r.nv_seeded)++r.nv_saves;
  auto nv_last=io.eeprom;bool nv_present=true;
 auto save_nv=[&](){
  if(io.eeprom_dirty){
   if(!nv_present||io.eeprom!=nv_last){daytona_nv::save(nvpath,io.eeprom);nv_last=io.eeprom;nv_present=true;++r.nv_saves;}
   io.eeprom_dirty=false;
  }
 };
 require(game.sound()!=nullptr,"REFERENCE SOUND BOARD MISSING");
 game.board().video().set_external_3d(true,true); // exact C2E desktop capture mode
 game.set_hud_edges(false);
 auto apply_display=[&](){
  const auto width=daytona_polish::logical_width(settings);
  game.set_stretch_backdrop(daytona_polish::effective_wide_background(settings));
  game.set_aspect(double(width)/384.0);
  require(game.screen_width()==width && game.board().video().margin()==int((width-496)/2) && !game.board().video().cpu_front(),"DISPLAY SETUP FAILED");
 };
 apply_display();
 require(game.board().video().external_3d() && game.frames()==0,"UNEXPECTED EXTERNAL RENDERER STATE");checked();
 m2packet::Builder builder;
 auto present=[&](){
  fp_probe::normalize();
  auto packet=daytona::vulkan::capture_frame(game,builder);
  require(submit(submit_context,&packet.pin,packet.bytes.get(),static_cast<size_t>(packet.pin.size),daytona_polish::presentation_mode(settings)|(settings.scale<<8)|(settings.linear<<16))==0,"VULKAN FRAME SUBMISSION FAILED");
  const auto expected_sample=game.frames()<60?1:(game.frames()/60)*60;
  require(r.vulkan.presented==game.frames() && r.vulkan.last_readback_frame==expected_sample,"VULKAN FRAME OR SAMPLE ACCOUNTING FAILED");
  fp_probe::normalize();checked();
 };
 begin(r,"FIRST FRAME");game.run_frame(rt::Inputs{});require(game.frames()==1 && game.instructions()>0,"ENGINE DID NOT ADVANCE ONE FRAME");checked();
 begin(r,"FIRST FRAME VALIDATION");require(game.screen_width()==daytona_polish::logical_width(settings) && rt::GameLoop::kHeight==384,"UNEXPECTED FRAMEBUFFER SIZE");
 r.first_ins=game.instructions();
 // B4 blank-EEPROM first-frame identity is historical; seeded and saved EEPROM
  // states have their own first-frame qualification. Record actual count above.
 begin(r,"PRESENTATION");present();
 r.first_hash=r.vulkan.last_gpu_fnv;r.first_valid=true;checked();
 require(ps5::mark_vulkan_frame_presented(),"FIRST VULKAN PRESENTATION NOT ACKNOWLEDGED");
 begin(r,"INPUT");require(ps5::initialize_input(),"NATIVE CONTROLLER INITIALIZATION FAILED");
 daytona_input::Session controls;
 // A racing wheel, if there is one. It has its own thread, and the game goes on without it.
 ps5::wheel::Wheel wheel;rt::DriveBoard drive_board;
 auto apply_wheel=[&](){wheel.configure(settings.wheel!=0,settings.wheel_range,settings.wheel_force,settings.wheel_invert!=0);};
 apply_wheel();wheel.start();
 // The force feedback commands the game sent its drive board in the last frame.
 auto drive_wheel=[&](){for(const auto c:io.drive_commands)drive_board.command(c);io.drive_commands.clear();if(controls.wheel_steers())wheel.drive(drive_board);};
 begin(r,"AUDIO");auto mixer=std::make_unique<daytona_audio::Mixer>();
 ps5::audio::NativeStream audio;
 require(audio.initialize(48000,2,ps5::audio::Limits{512,9216,12000}),"NATIVE AUDIO INITIALIZATION FAILED");
 // Main volume on the output stream; music and effects on the sound board's voices (both 100: the arcade mix).
 auto apply_volumes=[&](){audio.set_volume(settings.volume);audio.set_muted(settings.muted!=0);game.sound()->set_volumes(float(settings.music)/100.f,float(settings.effects)/100.f);};
 apply_volumes();
 const char* driver=SDL_GetCurrentAudioDriver();require(driver && std::strcmp(driver,"ps5")==0,"UNEXPECTED AUDIO DRIVER");
 require(ieee(),"IEEE CONTROL STATE CHANGED DURING AUDIO INIT");
 auto audio_report=[&](){r.audio=audio.stats();r.mixed=mixer->mixed;r.peak=mixer->peak;r.skew=mixer->peak_skew;r.clipped=mixer->clipped;r.nonfinite=mixer->nonfinite;};
 daytona_runtime::Clock clock(SDL_GetTicks());daytona_runtime::Pacing pacing;
 daytona_polish::Menu menu;menu.set_display_caps(daytona_output_mask,daytona_output_active,daytona_linear_available!=0);
 std::unique_ptr<daytona_menu_bitmap::Pixels> menu_pixels;
 auto pause_session=[&](){
  using namespace daytona_polish;
  r.elapsed=clock.sample(SDL_GetTicks());daytona_runtime::Clock paused(SDL_GetTicks());
  ++r.pauses;audio.pause();menu.enter();const auto before=settings;
  if(!menu_pixels)menu_pixels=std::make_unique<daytona_menu_bitmap::Pixels>();
  auto wheel_status=[&]{const auto s=wheel.state();return !settings.wheel?0:s.connected?2:s.waiting?3:1;};auto force_status=[&]{return unsigned(wheel.force());};
  auto shown=std::pair{wheel_status(),force_status()};
  auto redraw=[&](){
   shown={wheel_status(),force_status()};
   constexpr const char* wheels[]={"WHEEL: NOT USED","WHEEL: PRESS ITS PS BUTTON AND TURN IT","WHEEL: CONNECTED","WHEEL: FOUND - TURN IT A LITTLE"};
   constexpr const char* forces[]={"FORCE FEEDBACK: NOT RUNNING","FORCE FEEDBACK: READY","FORCE FEEDBACK: NOT AVAILABLE"};
   daytona_menu_bitmap::draw(*menu_pixels,menu,settings,settings_warning,wheels[shown.first],forces[shown.second]);require(show_menu(submit_context,menu_pixels->data(),menu_pixels->size())==0,"MENU PRESENT FAILED");fp_probe::normalize();checked();};
  redraw();bool exit=false;
  while(menu.page()!=Page::closed){
   SDL_Delay(10);controls.poll(wheel.state());paused.sample(SDL_GetTicks());
   if(controls.quit_requested()){exit=true;break;}
   const auto page=menu.page();const auto row=menu.row();const auto old=settings;
   const auto action=menu.key(controls.menu_key(),settings);
   if(old!=settings)apply_wheel();
   if(action==Action::exit){exit=true;break;}
   if(action==Action::resume)break;
   if(page!=menu.page()||row!=menu.row()||old!=settings||(page==Page::controls&&shown!=std::pair{wheel_status(),force_status()}))redraw();
  }
  if(!exit && (before.widescreen_3d!=settings.widescreen_3d || before.wide_background_2d!=settings.wide_background_2d || before.stretch_to_fill!=settings.stretch_to_fill || before.scale!=settings.scale)){apply_display();++r.display_changes;}
  if(before!=settings){require(daytona_polish::save(settings_path,settings),"SETTINGS SAVE FAILED");++r.settings_saves;settings_warning=false;}
  report_settings();controls.suppress_held();
  if(!exit){apply_volumes();audio.resume();}
  const auto now=SDL_GetTicks();r.paused_ms+=paused.sample(now);clock.discard(now);
  fp_probe::normalize();checked();return !exit;
 };
 begin(r,"GAMEPLAY");
 try{
  {
#if defined(M2_AUDIO_BUFFER_REUSE) && M2_AUDIO_BUFFER_REUSE
   std::vector<float> fm,pcm;
#endif
  for(uint64_t i=1;;++i){
   if(i>1){
    controls.poll(wheel.state());if(controls.quit_requested())break;
    if(controls.pause_edge()){if(!pause_session())break;controls.poll(wheel.state());if(controls.quit_requested())break;}
    const auto inputs=controls.map<rt::Inputs>(settings.sensitivity,settings.deadzone,settings.wheel_range);
    fp_probe::normalize();game.run_frame(inputs);require(ieee(),"IEEE CONTROL STATE CHANGED IN FRAME");
    drive_wheel();
   }
   require(game.frames()==i && game.screen_width()==daytona_polish::logical_width(settings),"UNEXPECTED FRAME COUNT OR WIDTH");
#if defined(M2_AUDIO_BUFFER_REUSE) && M2_AUDIO_BUFFER_REUSE
   game.sound()->take_fm_reuse(fm);
   game.sound()->take_pcm_reuse(pcm);
#else
   const auto fm=game.sound()->take_fm(),pcm=game.sound()->take_pcm();
#endif
   require(fm.size()%2==0 && pcm.size()%2==0,"INVALID STEREO SOUND BUFFER");
   require(mixer->push(fm.data(),fm.size()/2,pcm.data(),pcm.size()/2,[&](const std::int16_t* data,unsigned n){return audio.submit(data,n);}),"AUDIO MIX OR QUEUE FAILED");
   require(mixer->peak_skew<64 && audio.stats().errors==0 && mixer->nonfinite==0,"AUDIO STREAM HEALTH FAILURE");
   save_nv();require(ieee(),"IEEE CONTROL STATE CHANGED DURING SOUND DRAIN");
   check_heap();
   if(i>1)present(); // first frame already presented above
   if(i==1 || i%60==0){r.last_hash=r.vulkan.last_gpu_fnv;if(r.last_hash!=r.first_hash)++r.changed;}
   const uint64_t due=pacing.advance();r.elapsed=clock.sample(SDL_GetTicks());
   if(r.elapsed<due){require(due-r.elapsed<=std::numeric_limits<uint32_t>::max(),"FRAME TIMER RANGE");SDL_Delay(static_cast<uint32_t>(due-r.elapsed));}
   r.elapsed=clock.sample(SDL_GetTicks());r.frames=i;r.last_ins=game.instructions();
  }
  } // reusable audio buffers released before production teardown
  // No new engine frame is run after an exit request.
  r.elapsed=clock.sample(SDL_GetTicks());r.last_hash=r.vulkan.last_gpu_fnv;
  require(r.vulkan.presented==r.frames && r.vulkan.last_readback_frame==(r.frames<60?1:(r.frames/60)*60),"MISSING VULKAN PRESENTS OR SAMPLES");
  r.stage="SHUTDOWN";audio_report();audio.shutdown();save_nv();fp_probe::normalize();checked();
 }catch(...){audio_report();throw;} // audio RAII closes before controller/framebuffer/engine unwind
 // Scope exit closes controller handles and destroys the engine before Vulkan/SDL shutdown.
}
// C ABI boundary: no exception may escape to the consumer.
int session(void* opaque,DaytonaVulkanSubmit submit,DaytonaVulkanMenu show_menu,void* context) noexcept {
 auto& r=*static_cast<RunReport*>(opaque);
 try{fp_probe::normalize();run(r,submit,show_menu,context);fp_probe::normalize();checked();return 0;}
 catch(const std::exception& e){std::snprintf(r.error,sizeof r.error,"%.127s",e.what());}
 catch(...){std::snprintf(r.error,sizeof r.error,"UNKNOWN ENGINE EXCEPTION");}
 return 1;
}
}
int main(int,char**){
 RunReport r;
 {
  try{
   begin(r,"HEAP");verify_heap_start();checked();
   begin(r,"VULKAN STARTUP");
   r.startup_load=daytona_polish::load("/data/homebrew/PPSA98638/daytona-settings.bin",r.startup_settings);
   daytona_output_requested=r.startup_settings.output;checked();
   auto* log=std::fopen("/data/homebrew/PPSA98638/daytona-vulkan-last.txt","wb");
   require(log!=nullptr,"VULKAN REPORT OPEN FAILED");
   const int rc=daytona_vulkan_run(log,session,&r,&r.vulkan);
   const int closed=std::fclose(log);
   if(rc==DAYTONA_VULKAN_GPU_UNCERTAIN || r.vulkan.gpu_uncertain){
    // Do not perform normal platform/runtime teardown while GPU completion is uncertain.
    std::fprintf(stderr,"DAYTONA: GPU UNCERTAIN; EXIT WITHOUT NORMAL TEARDOWN\n");
    ps5::exit_to_dashboard();
   }
   require(rc==DAYTONA_VULKAN_OK && closed==0,r.error[0]?r.error:"VULKAN SESSION FAILED");
   require(r.vulkan.presented==r.frames && r.vulkan.last_readback_frame==r.frames,"FINAL VULKAN SAMPLE MISSING");
   r.last_hash=r.vulkan.last_gpu_fnv;
   fp_probe::normalize();checked();r.status="CLEAN_EXIT";r.stage="COMPLETE";
  }catch(const std::exception& e){if(!r.error[0])std::snprintf(r.error,sizeof r.error,"%.127s",e.what());}
  catch(...){std::snprintf(r.error,sizeof r.error,"UNKNOWN ENGINE EXCEPTION");}
 }
 fp_probe::normalize();
 ps5::shutdown();
 fp_probe::normalize();
 if(sdk_heap_snapshot().libc_fallbacks!=0){r.status="ERROR";r.stage="HEAP SHUTDOWN";if(!r.error[0])std::snprintf(r.error,sizeof r.error,"SDK HEAP LIBC FALLBACK");}
 if(!write_report(r))std::fprintf(stderr,"DAYTONA: RUNTIME REPORT WRITE FAILED\n");
 ps5::exit_to_dashboard();
}
