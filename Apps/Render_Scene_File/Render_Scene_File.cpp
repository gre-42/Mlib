#include <Mlib/Array/Verbose_Vector.hpp>
#include <Mlib/Io/Arg_Parser.hpp>
#include <Mlib/Macro_Executor/Asset_References.hpp>
#include <Mlib/Macro_Executor/Focus.hpp>
#include <Mlib/Macro_Executor/Notifying_Json_Macro_Arguments.hpp>
#include <Mlib/Macro_Executor/Translators.hpp>
#include <Mlib/Memory/Destruction_Guard.hpp>
#include <Mlib/Misc/Floating_Point_Exceptions.hpp>
#include <Mlib/OpenGL/Resource_Managers/Particle_Resources.hpp>
#include <Mlib/OpenGL/Resource_Managers/Rendering_Resources.hpp>
#include <Mlib/OpenGL/Resource_Managers/Trail_Resources.hpp>
#include <Mlib/Os/Env.hpp>
#include <Mlib/Os/Preload.hpp>
#include <Mlib/Os/Threads/Containers/Thread_Safe_String.hpp>
#include <Mlib/Os/Threads/J_Thread.hpp>
#include <Mlib/Os/Threads/Malloc_Map.hpp>
#include <Mlib/Os/Threads/Realtime_Threads.hpp>
#include <Mlib/Os/Threads/Termination_Manager.hpp>
#include <Mlib/Os/Threads/Thread_Affinity.hpp>
#include <Mlib/Os/Threads/Thread_Initializer.hpp>
#include <Mlib/Os/Threads/Thread_Safe_Promise.hpp>
#include <Mlib/Physics/Bullets/Bullet_Property_Db.hpp>
#include <Mlib/Physics/Dynamic_Lights/Dynamic_Light_Db.hpp>
#include <Mlib/Physics/Smoke_Generation/Surface_Contact_Db.hpp>
#include <Mlib/Players/Containers/Remote_Sites.hpp>
#include <Mlib/Players/Containers/Users.hpp>
#include <Mlib/Regex/Pathes.hpp>
#include <Mlib/Remote/Config_Server/Static_Http_Response_Generator.hpp>
#include <Mlib/Remote/Incremental_Objects/Scene_Level.hpp>
#include <Mlib/Remote/Remote_Params.hpp>
#include <Mlib/Remote/Remote_Role.hpp>
#include <Mlib/Remote/Statistics/Remote_Statistics_Verbosity.hpp>
#include <Mlib/Resource_Context/Rendering_Context.hpp>
#include <Mlib/Scene/Load_Scene.hpp>
#include <Mlib/Scene/Physics_Scene.hpp>
#include <Mlib/Scene/Physics_Scenes.hpp>
#include <Mlib/Scene/Remote/Config_Server/Game_Http_Response_Generator.hpp>
#include <Mlib/Scene/Remote/Config_Server/Index_Http_Response_Generator.hpp>
#include <Mlib/Scene/Remote/Remote_Config.hpp>
#include <Mlib/Scene/Remote/Remote_Verbosity.hpp>
#include <Mlib/Scene/Scene_Config.hpp>
#include <Mlib/Scene_Config/Scene_Graph_Config.hpp>
#include <Mlib/Scene_Graph/Render/Caching_Gpu_Object_Factory.hpp>
#include <Mlib/Scene_Graph/Resources/Scene_Node_Resources.hpp>
#include <Mlib/Strings/String_View_To_Number.hpp>
#include <Mlib/Time/Fps/Lag_Finder.hpp>
#include <Mlib/Time/Fps/Realtime_Dependent_Fps.hpp>
#include <Mlib/Time/Time_And_Pause.hpp>
#include <filesystem>
#ifndef WITHOUT_AUDIO
#include <Mlib/Audio/Audio_Context.hpp>
#include <Mlib/Audio/Audio_Device.hpp>
#include <Mlib/Audio/Audio_Distance_Model.hpp>
#include <Mlib/Audio/Audio_Listener.hpp>
#include <Mlib/Audio/Audio_Scene.hpp>
#include <Mlib/Audio/CHK.hpp>
#include <Mlib/Audio/List_Audio_Devices.hpp>
#endif
#ifndef WITHOUT_GRAPHICS
#include <Mlib/Layout/Layout_Constraints.hpp>
#include <Mlib/OpenGL/CHK.hpp>
#include <Mlib/OpenGL/Clear_Wrapper.hpp>
#include <Mlib/OpenGL/Deallocate/Render_Allocator.hpp>
#include <Mlib/OpenGL/IWindow.hpp>
#include <Mlib/OpenGL/Input_Config.hpp>
#include <Mlib/OpenGL/Key_Bindings/Base_Key_Combination.hpp>
#include <Mlib/OpenGL/Key_Bindings/Key_Configuration.hpp>
#include <Mlib/OpenGL/Key_Bindings/Lockable_Key_Descriptions.hpp>
#include <Mlib/OpenGL/Key_Bindings/Make_Key_Binding.hpp>
#include <Mlib/OpenGL/OpenGL_Object_Factory.hpp>
#include <Mlib/OpenGL/Render.hpp>
#include <Mlib/OpenGL/Render_Config.hpp>
#include <Mlib/OpenGL/Render_Logic_Gallery.hpp>
#include <Mlib/OpenGL/Render_Logics/Lambda_Render_Logic.hpp>
#include <Mlib/OpenGL/Render_Logics/Menu_Logic.hpp>
#include <Mlib/OpenGL/Render_Logics/Window_Logic.hpp>
#include <Mlib/OpenGL/Renderables/OpenGL_Vertex_Array_Renderer.hpp>
#include <Mlib/OpenGL/Renderer.hpp>
#include <Mlib/OpenGL/Text/Charsets.hpp>
#include <Mlib/OpenGL/Ui/Button_States.hpp>
#include <Mlib/OpenGL/Ui/Cursor_States.hpp>
#include <Mlib/OpenGL/Ui/Renderable_Hider/File_Renderable_Hider.hpp>
#include <Mlib/OpenGL/Ui/Renderable_Hider/Static_Renderable_Hider.hpp>
#include <Mlib/OpenGL/Ui/Renderable_Hider/Tty_Renderable_Hider.hpp>
#include <Mlib/Scene/Renderable_Scene.hpp>
#include <Mlib/Scene/Renderable_Scenes.hpp>
#include <Mlib/Scene_Graph/Rendered_Scene_Descriptor.hpp>
#else
#include <Mlib/Remote/Config_Server/Config_Server.hpp>
#endif

using namespace Mlib;

using S = VariableAndHash<std::string>;
#ifndef WITHOUT_GRAPHICS
static const auto& g = make_gamepad_button;

std::unique_ptr<JThread> render_thread(
    const ParsedArgs& args,
    ButtonStates& button_states,
    LockableKeyConfigurations& key_configurations,
    PhysicsScenes& physics_scenes,
    RenderableScenes& renderable_scenes,
    LoadScene& load_scene,
    Renderer& renderer,
    const SceneConfig& scene_config,
    MenuLogic& menu_logic)
{
    return std::make_unique<JThread>(
        "Render", ThreadAffinity::POOL,
        [&](){
        try {
            bool level_initialized = false;
            LambdaRenderLogic lrl{
                [&](const LayoutConstraintParameters& lx,
                    const LayoutConstraintParameters& ly,
                    const RenderConfig& render_config,
                    const SceneGraphConfig& scene_graph_config,
                    RenderResults* render_results,
                    const RenderedSceneDescriptor& frame_id)
                {
                    if (scene_graph_config.renderable_hider != nullptr) {
                        scene_graph_config.renderable_hider->process_input();
                    }
                    menu_logic.handle_events();
                    if (load_scene.level_loaded()) {
                        execute_render_allocators();
                        if (!level_initialized) {
                            if (!args.has_named("--no_physics") &&
                                !args.has_named("--single_threaded"))
                            {
                                for (auto& [n, r] : physics_scenes.guarded_iterable()) {
                                    r.start_physics_loop(
                                        ("Phys_" + n).substr(0, 15), ThreadAffinity::POOL,
                                        [&load_scene](){ return !load_scene.level_loaded(); });
                                }
                            }
                            for (size_t i = 0; i < 2; ++i) {
                                auto preload_frame_id = frame_id;
                                preload_frame_id.external_render_pass.pass |= ExternalRenderPassType::PRELOAD_MASK;
                                renderable_scenes.render_toplevel(
                                    lx,
                                    ly,
                                    render_config,
                                    scene_graph_config,
                                    render_results,
                                    preload_frame_id);
                            }
                            level_initialized = true;
                            set_not_preloaded_behavior(NotPreloadedBehavior::WARN);
                            RenderingContextStack::primary_rendering_resources().prune();
                        }
                        renderable_scenes.render_toplevel(
                            lx,
                            ly,
                            render_config,
                            scene_graph_config,
                            render_results,
                            frame_id);
                        if (args.has_named("--single_threaded")) {
                            for (auto& [_, r] : physics_scenes.guarded_iterable()) {
                                if (!r.physics_set_fps_.paused()) {
                                    r.physics_iteration({std::chrono::steady_clock::now(), PauseStatus::RUNNING});
                                }
                                r.physics_set_fps_.execute_oldest_funcs();
                            }
                        }
                    } else if (auto rs = renderable_scenes.try_get("loading"); rs != nullptr) {
                        execute_render_allocators();
                        if (rs->selected_cameras_.camera_node_exists()) {
                            rs->render_toplevel(
                                lx,
                                ly,
                                render_config,
                                scene_graph_config,
                                render_results,
                                frame_id);
                        }
                    } else {
                        clear_color({0.2f, 0.2f, 0.2f, 1.f});
                    }
                }};
            ReadPixelsLogic rpl{ lrl, button_states, key_configurations, ReadPixelsRole::SCREENSHOT };
            ClearWrapperGuard clear_wrapper_guard;
            renderer.render(rpl, scene_config.scene_graph_config);
        } catch (...) {
            add_unhandled_exception(std::current_exception());
        }
    });
}
#endif

void print_debug_info(
    const ParsedArgs& args,
    PhysicsScenes& physics_scenes)
{
    if (args.has_named("--print_search_time") ||
        args.has_named("--print_compression_ratio") ||
        args.has_named("--optimize_search_time") ||
        args.has_named("--plot_triangle_bvh"))
    {
        for (const auto& [n, r] : physics_scenes.guarded_iterable()) {
            if (args.has_named("--print_search_time")) {
                linfo() << n << " search time";
                r.print_physics_engine_search_time();
            }
            if (args.has_named("--optimize_search_time")) {
                r.physics_engine_.rigid_bodies_.optimize_search_time(lraw().ref());
            }
            if (args.has_named("--plot_triangle_bvh")) {
                r.plot_physics_triangle_bvh_svg(n + "_xz.svg", 0, 2);
                r.plot_physics_triangle_bvh_svg(n + "_xy.svg", 0, 1);
            }
            if (args.has_named("--print_compression_ratio")) {
                r.physics_engine_.rigid_bodies_.print_compression_ratio();
            }
        }
    }
}

JThread loader_thread(
    const ParsedArgs& args,
    RemoteSites& remote_sites,
    PhysicsScenes& physics_scenes,
    #ifndef WITHOUT_AUDIO
    std::chrono::steady_clock::duration render_delay,
    std::chrono::steady_clock::duration velocity_dt,
    #endif
    #ifndef WITHOUT_GRAPHICS
    RenderableScenes& renderable_scenes,
    #endif
    LoadScene& load_scene
)
{
    return JThread{
        "Scene loader", ThreadAffinity::POOL,
        [&
        #ifndef WITHOUT_AUDIO
        , render_delay, velocity_dt
        #endif
        ](){
        try {
            #ifndef WITHOUT_AUDIO
            AudioResourceContext arc;
            #endif
            {
                #ifndef WITHOUT_AUDIO
                AudioResourceContextGuard arcg{ arc };
                AudioListener::set_gain(safe_stof(args.named_svalue("--audio_gain", "1")));
                #endif
                // GlContextGuard gcg{ render2.window() };
                load_scene();
                #if defined(WITHOUT_GRAPHICS) && !defined(WITHOUT_AUDIO)
                #error "WITHOUT_GRAPHICS implies WITHOUT_AUDIO"
                #endif
                #ifndef WITHOUT_AUDIO
                renderable_scenes["primary_scene_" + remote_sites.get_local_user(0)->full_name].instantiate_audio_listener(
                    render_delay,
                    velocity_dt);
                #endif
                if (!args.has_named("--no_physics")) {
                    #ifndef WITHOUT_GRAPHICS
                    if (args.has_named("--no_render"))
                    #endif
                    {
                        for (auto& [n, r] : physics_scenes.guarded_iterable()) {
                            r.start_physics_loop(("Phys_" + n).substr(0, 15), ThreadAffinity::POOL, [](){ return false; /*loading*/ });
                        }
                    }
                }
                load_scene.notify_level_loaded();
                remote_sites.set_user_status(UserTypes::ALL_LOCAL, UserStatus::LEVEL_LOADED);
            }

            print_debug_info(args, physics_scenes);

        } catch (...) {
            add_unhandled_exception(std::current_exception());
        }
    }};
}

#ifndef WITHOUT_GRAPHICS
static void main_func(
    std::function<void(uint32_t)> char_callback,
    ButtonStates& button_states,
    CursorStates& cursor_states,
    CursorStates& scroll_wheel_states,
    size_t args_num_renderings,
    Renderer* renderer,
    const InputConfig& input_config,
    const std::function<void()>& event_callback)
{
    if (renderer == nullptr) {
        linfo() << "Exiting because of --no_render";
    } else {
        handle_events(*renderer, &char_callback, &button_states, &cursor_states, &scroll_wheel_states, input_config, event_callback);
        if (args_num_renderings != SIZE_MAX) {
            linfo() << "Exiting because of --num_renderings";
        }
        // if (!render2.window_should_close() && !unhandled_exceptions_occured()) {
        //     ui_focus.focuses = {Focus::SCENE, Focus::LOADING};
        //     num_renderings = 1;
        //     render2(
        //         rs.render_logics_,
        //         scene_config.scene_graph_config);
        //     ui_focus.focuses = {};
        // }
    }
}
#endif

int main(int argc, char** argv) {
    enable_floating_point_exceptions();
    convert_sigterm_to_exception();
    init_file_storage();
    reserve_realtime_threads(0);
    ThreadInitializer ti{"Main", ThreadAffinity::POOL};

    const char* help =
        "Usage: render_scene_file scene.scn.json\n"
        "    [--help]\n"
        "    [--www_dir <dir>]\n"
        "    [--app_reldir <dir>]\n"
        "    [--tmp_reldir <dir>]\n"
        "    [--external <dir>]\n"
        "    [--resources <dir>]\n"
        "    [--wire_frame]\n"
        "    [--cull_faces]\n"
        "    [--fly]\n"
        "    [--rotate]\n"
        "    [--swap_interval <interval>]\n"
        "    [--nsamples_msaa <nsamples>]\n"
        "    [--lightmap_nsamples_msaa <nsamples>]\n"
        "    [--imposter_nsamples_msaa <nsamples>]\n"
        "    [--min_sample_shading <rate>]\n"
        "    [--fxaa]\n"
        "    [--max_distance_black <distance>]\n"
        "    [--small_aggregate_update_interval <interval>]\n"
        "    [--large_max_offset_deviation <interval>]\n"
        "    [--windowed_width <width>]\n"
        "    [--windowed_height <height>]\n"
        "    [--fullscreen_width <width>]\n"
        "    [--fullscreen_height <height>]\n"
        "    [--scene_lightmap_width <width>]\n"
        "    [--scene_lightmap_height <height>]\n"
        "    [--black_lightmap_width <width>]\n"
        "    [--black_lightmap_height <height>]\n"
        "    [--scene_skidmarks_width <width>]\n"
        "    [--scene_skidmarks_height <height>]\n"
        "    [--scene_water_waves_width <width>]\n"
        "    [--scene_water_waves_height <height>]\n"
        "    [--scene_sea_spray_width <width>]\n"
        "    [--scene_sea_spray_height <height>]\n"
        "    [--fullscreen]\n"
        "    [--no_double_buffer]\n"
        "    [--anisotropic_filtering_level <value>]\n"
        "    [--no_normalmaps]\n"
        "    [--no_physics]\n"
        "    [--physics_dt <dt>]\n"
        "    [--render_dt <dt>]\n"
        "    [--input_polling_interval <dt>]\n"
        "    [--render_max_residual_time <dt>]\n"
        "    [--no_control_physics_fps ]\n"
        "    [--control_render_fps]\n"
        "    [--print_render_fps_interval <n>]\n"
        "    [--fullscreen_refresh_rate <Hz>]\n"
        "    [--print_physics_residual_time]\n"
        "    [--print_render_residual_time]\n"
        "    [--draw_distance_add <value>]\n"
        "    [--far_plane <value>]\n"
        "    [--record_track_basename <value>]\n"
        "    [--devel_mode {0|1}]\n"
        "    [--flavor <flavor>]\n"
        "    [--mesh <obj.gz>]\n"
        "    [--animated_mesh <mhx2.gz>]\n"
        "    [--audio <mp3>]\n"
        "    [--compressed]\n"
        "    [--parking_brake_velocity <x>]\n"
        "    [--slow_velocity <x>]\n"
        "    [--stiction_coefficient <x>]\n"
        "    [--friction_coefficient <x>]\n"
        "    [--max_extra_friction <x>]\n"
        "    [--max_extra_w <x>]\n"
        "    [--longitudinal_friction_steepness <x>]\n"
        "    [--lateral_friction_steepness <x>]\n"
        "    [--no_slip <x>]\n"
        "    [--no_avoid_burnout]\n"
        "    [--wheel_penetration_depth <x>]\n"
        "    [--max_triangle_count <n>]\n"
        "    [--sparse_triangle_cluster_width <width>]\n"
        "    [--medium_triangle_cluster_width <width>]\n"
        "    [--dense_triangle_cluster_width <width>]\n"
        "    [--object_cluster_width <width>]\n"
        #ifndef WITHOUT_GRAPHICS
        "    [--no_vfx]\n"
        "    [--depth_fog_vfx]\n"
        "    [--low_pass]\n"
        "    [--high_pass]\n"
        "    [--bloom_x <niterations>]\n"
        "    [--bloom_y <niterations>]\n"
        "    [--bloom_threshold <threshold>]\n"
        "    [--bloom_std <stddev>]\n"
        "    [--bloom_intensities <intensities>]\n"
        "    [--motion_interpolation]\n"
        "    [--no_render]\n"
        #endif
        "    [--save_playback]\n"
        "    [--optimize_search_time]\n"
        "    [--plot_triangle_bvh]\n"
        "    [--show_mouse_cursor]\n"
        "    [--nsubsteps <n>]\n"
        "    [--bvh_max_size <r>]\n"
        "    [--static_radius <r>]\n"
        "    [--print_search_time]\n"
        "    [--print_compression_ratio]\n"
        "    [--num_renderings <n>]\n"
        "    [--audio_gain <f>]\n"
        "    [--show_debug_wheels]\n"
        "    [--show_global_log]\n"
        "    [--write_loaded_resources <dir>]\n"
        "    [--audio_frequency <value>]\n"
        "    [--audio_alpha <value>]\n"
        "    [--audio_distance_model <value>]\n"
        "    [--tty_hider]\n"
        "    [--show_only <name>]\n"
        "    [--show_only_file <filename>]\n"
        "    [--show_hitbox]\n"
        "    [--show_massbox]\n"
        "    [--world_rpm <rpm>]\n"
        "    [--user_count <n>]\n"
        "    [--remote_site_id <id>]\n"
        #ifndef WITHOUT_GRAPHICS
        "    [--remote_role {server,client}]\n"
        #endif
        "    [--udp_ip <ip>]\n"
        "    [--udp_port <port>]\n"
        #ifdef WITHOUT_GRAPHICS
        "    [--http_ip <ip>]\n"
        "    [--http_port <port>]\n"
        #else
        "    [--check_al_errors]\n"
        "    [--check_gl_errors]\n"
        "    [--print_gl_calls]\n"
        "    [--print_glfw_calls]\n"
        "    [--print_lag]\n"
        "    [--print_rendered_materials]\n"
        "    [--rgba_debug_image <name>]\n"
        "    [--window_title <title>]\n"
        #endif
        "    [--print_remote_data]\n"
        "    [--print_remote_metadata]\n"
        "    [--thread_limit <n>]\n"
        #ifdef MALLOC_WRAPPING_ENABLED
        "    [--wrap_malloc]\n"
        #endif
        "    [--verbose]";
    const ArgParser parser(
        help,
        {"--help",
         "--wire_frame",
         "--cull_faces",
         "--fly",
         "--rotate",
         "--no_physics",
         "--fullscreen",
         "--no_double_buffer",
         "--no_normalmaps",
         "--print_physics_residual_time",
         "--print_render_residual_time",
         "--single_threaded",
         #ifndef WITHOUT_GRAPHICS
         "--no_vfx",
         "--depth_fog_vfx",
         "--low_pass",
         "--high_pass",
         "--motion_interpolation",
         "--no_render",
         #endif
         "--save_playback",
         "--optimize_search_time",
         "--plot_triangle_bvh",
         "--compressed",
         "--show_mouse_cursor",
         "--no_slip",
         "--no_avoid_burnout",
         "--print_search_time",
         "--print_compression_ratio",
         "--no_control_physics_fps",
         "--control_render_fps",
         "--fxaa",
         "--tty_hider",
         "--show_hitbox",
         "--show_massbox",
         #ifndef WITHOUT_AUDIO
         "--check_al_errors",
         #endif
         #ifndef WITHOUT_GRAPHICS
         "--check_gl_errors",
         "--print_gl_calls",
         "--print_glfw_calls",
         "--print_lag",
         "--print_rendered_materials",
         #endif
         "--print_remote_data",
         "--print_remote_metadata",
         "--print_remote_stats",
         "--wrap_malloc",
         "--verbose"},
        {"--www_dir",
         "--app_reldir",
         "--tmp_reldir",
         "--external",
         "--resources",
         "--record_track_basename",
         "--devel_mode",
         "--flavor",
         "--mesh",
         "--animated_mesh",
         "--audio",
         "--swap_interval",
         "--fullscreen_refresh_rate",
         "--nsamples_msaa",
         "--lightmap_nsamples_msaa",
         "--imposter_nsamples_msaa",
         "--min_sample_shading",
         "--anisotropic_filtering_level",
         "--max_distance_black",
         "--small_aggregate_update_interval",
         "--large_aggregate_update_interval",
         "--print_render_fps_interval",
         "--windowed_width",
         "--windowed_height",
         "--fullscreen_width",
         "--fullscreen_height",
         "--scene_lightmap_width",
         "--scene_lightmap_height",
         "--black_lightmap_width",
         "--black_lightmap_height",
         "--scene_skidmarks_width",
         "--scene_skidmarks_height",
         "--scene_water_waves_width",
         "--scene_water_waves_height",
         "--scene_sea_spray_width",
         "--scene_sea_spray_height",
         "--static_radius",
         "--bvh_max_size",
         "--physics_dt",
         "--nsubsteps",
         "--render_dt",
         "--input_polling_interval",
         "--render_max_residual_time",
         "--parking_brake_velocity",
         "--slow_velocity",
         "--stiction_coefficient",
         "--friction_coefficient",
         "--max_extra_w",
         "--max_extra_friction",
         "--longitudinal_friction_steepness",
         "--lateral_friction_steepness",
         "--wheel_penetration_depth",
         "--max_triangle_count",
         "--sparse_triangle_cluster_width",
         "--medium_triangle_cluster_width",
         "--dense_triangle_cluster_width",
         "--object_cluster_width",
         "--draw_distance_add",
         "--far_plane",
         "--num_renderings",
         "--audio_gain",
         "--show_debug_wheels",
         "--show_global_log",
         "--write_loaded_resources",
         "--audio_frequency",
         "--audio_alpha",
         "--audio_distance_model",
         "--world_rpm",
         "--user_count",
         "--remote_site_id",
         #ifndef WITHOUT_GRAPHICS
         "--remote_role",
         #endif
         "--udp_ip",
         "--udp_port",
         #ifdef WITHOUT_GRAPHICS
         "--http_ip",
         "--http_port",
         #else
         "--bloom_x",
         "--bloom_y",
         "--bloom_threshold",
         "--bloom_std",
         "--bloom_intensities",
         "--show_only",
         "--show_only_file",
         "--rgba_debug_image",
         "--window_title",
         #endif
         "--thread_limit",
        });
    try {
        const auto args = parser.parsed(argc, argv);
        if (args.has_named("--help")) {
            lout() << help;
            return 0;
        }
        if (args.has_named_value("--www_dir")) {
            append_mount_point({FileStorageLocationType::WWW_DIR, args.named_value("--www_dir")});
        }
        if (args.has_named_value("--app_reldir")) {
            set_app_reldir(args.named_value("--app_reldir"));
            auto a = get_appdata_directory();
            append_mount_point({FileStorageLocationType::EXTERNAL, a});
        }
        if (args.has_named_value("--tmp_reldir")) {
            set_tmp_reldir(args.named_value("--tmp_reldir"));
            auto a = get_tmpdata_directory();
            append_mount_point({FileStorageLocationType::TMP_DATA, a});
        }
        if (auto e = args.try_named_value("--external")) {
            append_mount_point({FileStorageLocationType::EXTERNAL, *e});
        }
        if (args.has_named_value("--resources")) {
            for (const auto& dir : split_semicolon_separated_pathes(args.named_value("--resources"))) {
                append_mount_point({FileStorageLocationType::RESOURCES, dir});
            }
        }
        if (args.has_named_value("--thread_limit")) {
            set_thread_limit(safe_sto<uint32_t>(args.named_svalue("--thread_limit")));
        }
        args.assert_num_unnamed(1);
        auto initial_main_scene_filename = Utf8Path{args.unnamed_value(0)};
        auto main_scene_filename = initial_main_scene_filename;
        {
            auto verbosity = IoVerbosity::SILENT;
            if (args.has_named("--print_remote_data")) {
                verbosity |= IoVerbosity::DATA;
            }
            if (args.has_named("--print_remote_metadata")) {
                verbosity |= IoVerbosity::METADATA;
            }
            set_remote_io_verbosity(verbosity);
        }
        if (args.has_named("--print_remote_stats")) {
            set_print_transmission_stastics(true);
        }
        #ifdef MALLOC_WRAPPING_ENABLED
        if (args.has_named("--wrap_malloc")) {
            enable_wrap_malloc();
        }
        #endif
        #ifndef WITHOUT_AUDIO
        if (args.has_named("--check_al_errors")) {
            check_al_errors(CheckAlErrors::ENABLED);
        }
        list_audio_devices(linfo(LogFlags::NO_APPEND_NEWLINE).ref());
        AudioDevice audio_device;
        linfo() << "Selected audio device: " << audio_device.get_name();
        AudioContext audio_context{audio_device, safe_stou(args.named_svalue("--audio_frequency", "0"))};
        linfo() << "Audio frequency: " << audio_device.get_frequency();
        AudioScene::set_default_alpha(safe_stof(args.named_svalue("--audio_alpha", "0.1")));
        AudioScene::set_distance_model(audio_distance_model_from_string(args.named_svalue("--audio_distance_model", "inverse_distance_clamped")));
        #endif
        #ifndef WITHOUT_GRAPHICS
        if (args.has_named("--check_gl_errors")) {
            check_gl_errors(CheckGlErrors::ENABLED);
        }
        if (args.has_named("--print_gl_calls")) {
            print_gl_calls(PrintGlCalls::ENABLED);
        }
        if (args.has_named("--print_glfw_calls")) {
            print_glfw_calls(PrintGlfwCalls::ENABLED);
        }
        if (args.has_named("--print_lag")) {
            set_lag_finders_enabled(true);
        }
        if (args.has_named("--print_rendered_materials")) {
            print_rendered_materials(PrintRenderedMaterials::ENABLED);
        }
        auto window_title = args.named_svalue("--window_title", "");
        auto generate_window_title = [&](){
            return window_title + main_scene_filename.string();
        };

        std::atomic_size_t num_renderings;
        RenderConfig render_config{
            .nsamples_msaa = safe_stoi(args.named_svalue("--nsamples_msaa", "2")),
            .lightmap_nsamples_msaa = safe_stoi(args.named_svalue("--lightmap_nsamples_msaa", "4")),
            .imposter_nsamples_msaa = safe_stoi(args.named_svalue("--imposter_nsamples_msaa", "4")),
            .min_sample_shading = safe_stof(args.named_svalue("--min_sample_shading", "0")),
            .vfx = !args.has_named("--no_vfx"),
            .fxaa = args.has_named("--fxaa"),
            .cull_faces = args.has_named("--cull_faces")
                ? BoolRenderOption::ON
                : BoolRenderOption::UNCHANGED,
            .wire_frame = args.has_named("--wire_frame")
                ? BoolRenderOption::ON
                : BoolRenderOption::UNCHANGED,
            .window_title = generate_window_title(),
            .windowed_width = safe_stoi(args.named_svalue("--windowed_width", "800")),
            .windowed_height = safe_stoi(args.named_svalue("--windowed_height", "600")),
            .fullscreen_width = safe_stoi(args.named_svalue("--fullscreen_width", "0")),
            .fullscreen_height = safe_stoi(args.named_svalue("--fullscreen_height", "0")),
            .motion_interpolation = args.has_named("--motion_interpolation"),
            .fullscreen = args.has_named("--fullscreen"),
            .double_buffer = !args.has_named("--no_double_buffer"),
            .anisotropic_filtering_level = safe_stou(args.named_svalue("--anisotropic_filtering_level", "8")),
            .normalmaps = !args.has_named("--no_normalmaps"),
            .swap_interval = safe_stoi(args.named_svalue("--swap_interval", "1")),
            .fullscreen_refresh_rate = safe_stoi(args.named_svalue("--fullscreen_refresh_rate", "0")),
            .draw_distance_add = safe_stof(args.named_svalue("--draw_distance_add", "inf"))};
        InputConfig input_config{
            .polling_interval_seconds = safe_stof(args.named_svalue("--input_polling_interval", "0.00416667")),
            .show_mouse_cursor = args.has_named("--show_mouse_cursor"),
        };
        #endif
        auto physics_dt = safe_stof(args.named_svalue("--physics_dt", "0.01667"));
        #ifndef WITHOUT_GRAPHICS
        auto render_delay = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            std::chrono::duration<float>{ 1.0f * physics_dt });
        auto velocity_dt = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            std::chrono::duration<float>{ 0.1f * physics_dt });
        RealtimeDependentFps render_set_fps{
            "Render set FPS: ",
            safe_stof(args.named_svalue("--render_dt", "0.01667")),
            render_delay,
            safe_stof(args.named_svalue("--render_max_residual_time", "0.5")),
            args.has_named("--control_render_fps"),
            args.has_named("--print_render_residual_time"),
            0.05f,
            0.05f,
            safe_stou(args.named_svalue("--print_render_fps_interval", "-1"))};
        // Declared as first class to let destructors of other classes succeed.
        Render render{
            render_config,
            input_config,
            num_renderings,
            render_set_fps.set_fps,
            [&render_set_fps]() { return render_set_fps.ft.frame_time(); } };
        render.print_hardware_info(linfo(LogFlags::NO_APPEND_NEWLINE).ref());

        ButtonStates button_states;
        CursorStates cursor_states;
        CursorStates scroll_wheel_states;
        LockableKeyConfigurations confirm_key_configurations;
        uint32_t ngamepads = 2;
        VerboseVector<ButtonPress> confirm_button_press("Confirm button press");
        confirm_button_press.reserve(ngamepads);
        {
            auto locked_key_configs = confirm_key_configurations
                .lock_exclusive_for(std::chrono::seconds(2), "Key configurations");
            BaseKeyCombination confirm_key_combination_0{{{
                BaseKeyBinding{
                    .key = S("ENTER"),
                    .gamepad_button = g(0, "A"),
                    .tap_button = g(0, "START")}}}};
            locked_key_configs->insert(0, "confirm", { std::move(confirm_key_combination_0) });
            confirm_button_press.emplace_back(button_states, confirm_key_configurations, 0, "confirm", "");
            for (uint32_t i = 1; i < ngamepads; ++i) {
                BaseKeyCombination confirm_key_combination_i{{{
                    BaseKeyBinding{.gamepad_button = g(i, "A")}}}};
                locked_key_configs->insert(i, "confirm", { std::move(confirm_key_combination_i) });
                confirm_button_press.emplace_back(button_states, confirm_key_configurations, i, "confirm", "");
            }
        }
        UiFocuses ui_focuses{ "focus.json", FileStorageLocationTypes::EXTERNAL };
        ui_focuses.try_load();
        // FifoLog fifo_log{10 * 1000};

        WindowUserClass window_user_object{
            .window_position{
                .fullscreen_width = render_config.fullscreen_width,
                .fullscreen_height = render_config.fullscreen_height,
            },
            .button_states = button_states,
            .exit_on_escape = false};
        MenuUserClass menu_user_object{
            .button_states = button_states,
            .ui_focuses = ui_focuses};
        WindowLogic window_logic{
            render.glfw_window(),
            window_user_object};
        MenuLogic menu_logic{menu_user_object};
        #else
        Utf8Path private_dir = "private";
        Utf8Path public_dir = "public";
        auto index_generator = std::make_shared<IndexHttpResponseGenerator>(private_dir);
        auto game_generator = std::make_shared<GameHttpResponseGenerator>(private_dir);
        auto static_generator = std::make_shared<StaticHttpResponseGenerator>();
        auto response_generators = std::vector<std::shared_ptr<IHttpResponseGenerator>>{
            index_generator,
            game_generator,
            static_generator
        };
        auto error_generator = static_generator;
        ConfigServer config_server{
            RemoteSocket{
                "",
                args.named_svalue("--http_ip"),
                safe_sto<uint16_t>(args.named_svalue("--http_port"))
            },
            public_dir,
            std::move(response_generators),
            std::move(error_generator)};
        #endif
        NotifyingJsonMacroArguments external_json_macro_arguments;

        std::optional<RemoteParams> remote_params;
        #ifdef WITHOUT_GRAPHICS
        remote_params.emplace(
            safe_sto<RemoteSiteId>(args.named_svalue("--remote_site_id")),
            RemoteRole::SERVER,
            RemoteSocket{
                "",
                args.named_svalue("--udp_ip"),
                safe_sto<uint16_t>(args.named_svalue("--udp_port"))
            });
        NUserCountType user_count = 0;
        #else
        if (args.has_named_value("--remote_role")) {
            remote_params.emplace(
                safe_sto<RemoteSiteId>(args.named_svalue("--remote_site_id")),
                remote_role_from_string(args.named_svalue("--remote_role")),
                RemoteSocket{
                    "",
                    args.named_svalue("--udp_ip"),
                    safe_sto<uint16_t>(args.named_svalue("--udp_port"))
                });
        }
        auto user_count = safe_sto<NUserCountType>(args.named_svalue("--user_count", "1"));
        #endif
        Users users;
        RemoteSites remote_sites{ {users, CURRENT_SOURCE_LOCATION}, remote_params };
        // Setting the user count this is done in the script,
        // so it can be changed by reloading the scene.
        // remote_sites.set_local_user_count(user_count);
        RemoteConfig remote_config{
            .game = remote_params
            #ifdef WITHOUT_GRAPHICS
            , .admin_socket = DanglingBaseClassRef<ConfigServer>{config_server, CURRENT_SOURCE_LOCATION}
            #endif
        };
        RemoteConfigAndSites remote_config_and_sites{
            .sites = remote_sites,
            .config = remote_config
        };
        {
            auto record_track_basename = args.try_named_value("--record_track_basename");
            auto rgba_debug_image = args.try_named_value("--rgba_debug_image");
            nlohmann::json j{
                {"primary_scene_fly", args.has_named("--fly")},
                {"primary_scene_rotate", args.has_named("--rotate")},
                {"primary_scene_depth_fog", args.has_named("--depth_fog_vfx")},
                {"primary_scene_low_pass", args.has_named("--low_pass")},
                {"primary_scene_high_pass", args.has_named("--high_pass")},
                {"primary_scene_bloom_iterations", FixedArray<unsigned int, 2>{
                    safe_stou(args.named_svalue("--bloom_x", "3")),
                    safe_stou(args.named_svalue("--bloom_y", "3"))}},
                {"primary_scene_bloom_thresholds", fixed_full<float, 3>(
                    safe_stof(args.named_svalue("--bloom_threshold", "1")))},
                {"primary_scene_bloom_std", fixed_full<float, 2>(
                    safe_stof(args.named_svalue("--bloom_std", "4")))},
                {"primary_scene_bloom_intensities", fixed_full<float, 3>(
                    safe_stof(args.named_svalue("--bloom_intensities", "4")))},
                {"primary_scene_bloom_mode", args.named_svalue("--bloom_mode", "sky")},
                {"primary_scene_with_skybox", true},
                {"primary_scene_with_flying_logic", true},
                {"primary_scene_save_playback", args.has_named("--save_playback")},
                {"far_plane", safe_stof(args.named_svalue("--far_plane", "100000"))},
                {"record_track_basename", (record_track_basename == nullptr)
                    ? nlohmann::json()
                    : nlohmann::json(*record_track_basename)},
                {"rgba_debug_image", (rgba_debug_image == nullptr)
                    ? nlohmann::json()
                    : nlohmann::json(*rgba_debug_image)},
                {"if_devel", safe_stob(args.named_svalue("--devel_mode", "0"))},
                {"if_show_debug_wheels", args.has_named("--show_debug_wheels")},
                {"if_show_global_log", args.has_named("--show_global_log")},
                {"if_android", false},
                {"if_web", false},
                {"if_compressed", args.has_named("--compressed")},
                #ifdef WITHOUT_AUDIO
                {"if_audio", false},
                #else
                {"if_audio", true},
                #endif
                #ifdef WITHOUT_GRAPHICS
                {"if_graphics", false},
                #else
                {"if_graphics", true},
                #endif
                {"flavor", args.named_svalue("--flavor", "main")},
                {"mesh", args.named_svalue("--mesh", "obj")},
                {"animated_mesh", args.named_svalue("--animated_mesh", "mhx2")},
                {"audio", args.named_svalue("--audio", "wav")},
                {"imposter_nsamples_msaa", safe_stoi(args.named_svalue("--imposter_nsamples_msaa", "1"))},
                {"scene_lightmap_width", safe_stoi(args.named_svalue("--scene_lightmap_width", "2048"))},
                {"scene_lightmap_height", safe_stoi(args.named_svalue("--scene_lightmap_height", "2048"))},
                {"black_lightmap_width", safe_stoi(args.named_svalue("--black_lightmap_width", "1024"))},
                {"black_lightmap_height", safe_stoi(args.named_svalue("--black_lightmap_height", "1024"))},
                {"scene_skidmarks_width", safe_stoi(args.named_svalue("--scene_skidmarks_width", "2048"))},
                {"scene_skidmarks_height", safe_stoi(args.named_svalue("--scene_skidmarks_height", "2048"))},
                {"scene_water_waves_width", safe_stoi(args.named_svalue("--scene_water_waves_width", "512"))},
                {"scene_water_waves_height", safe_stoi(args.named_svalue("--scene_water_waves_height", "512"))},
                {"scene_sea_spray_width", safe_stoi(args.named_svalue("--scene_sea_spray_width", "2048"))},
                {"scene_sea_spray_height", safe_stoi(args.named_svalue("--scene_sea_spray_height", "2048"))},
                {"selected_user_count", user_count},
                #ifndef WITHOUT_GRAPHICS
                {"remote_role", args.named_svalue("--remote_role", "none")},
                #else
                {"remote_role", "server"},
                #endif
                {"max_triangle_count", safe_stox<uint32_t>(args.named_svalue("--max_triangle_count", "10000"))},
                {"sparse_triangle_cluster_width", safe_stof(args.named_svalue("--sparse_triangle_cluster_width", "3e3"))},
                {"medium_triangle_cluster_width", safe_stof(args.named_svalue("--medium_triangle_cluster_width", "700"))},
                {"dense_triangle_cluster_width", safe_stof(args.named_svalue("--dense_triangle_cluster_width", "250"))},
                {"object_cluster_width", safe_stof(args.named_svalue("--object_cluster_width", "500"))},
                {"world_rpm", safe_stof(args.named_svalue("--world_rpm", "0"))}};
            {
                auto show_hitbox = args.has_named("--show_hitbox");
                auto show_massbox = args.has_named("--show_massbox");
                j["show_hitbox"] = show_hitbox;
                j["show_massbox"] = show_massbox;
                j["hitbox_massbox_triangulation"] = (show_hitbox || show_massbox)
                    ? "delaunay"
                    : "disabled";
                j["hitbox_massbox_material"] = (show_hitbox || show_massbox)
                    ? "attr_visible|attr_collide|obj_hitbox|attr_convex|surface_base_metal"
                    : "attr_collide|obj_hitbox|attr_convex|surface_base_metal";
            }
            external_json_macro_arguments.merge_and_notify(JsonMacroArguments{std::move(j)});
        }
        #ifndef WITHOUT_GRAPHICS
        IRenderableHider* renderable_hider = nullptr;
        auto set_renderable_hider = [&](IRenderableHider& rh){
            if (renderable_hider != nullptr) {
                throw std::runtime_error("Multiple renderable hiders provided");
            }
            renderable_hider = &rh;
        };
        std::optional<FileRenderableHider> file_renderable_hider;
        if (auto it = args.try_named_value("--show_only_file"); it != nullptr) {
            set_renderable_hider(file_renderable_hider.emplace(button_states, *it));
        }
        std::optional<TtyRenderableHider> tty_renderable_hider;
        if (auto it = args.try_named_value("--tty_hider"); it != nullptr) {
            set_renderable_hider(tty_renderable_hider.emplace(button_states));
        }
        std::optional<StaticRenderableHider> static_renderable_hider;
        if (auto it = args.try_named_value("--show_only"); it != nullptr) {
            set_renderable_hider(static_renderable_hider.emplace(VariableAndHash{args.named_svalue("--show_only", "")}));
        }
        size_t args_num_renderings = safe_stoz(args.named_svalue("--num_renderings", "-1"));
        #endif
        LocalSceneLevel local_scene_level;
        while (
            #ifndef WITHOUT_GRAPHICS
            !render.window_should_close() &&
            #else
            !config_server.application_should_exit() &&
            #endif
            !unhandled_exceptions_occured())
        {
            set_not_preloaded_behavior(NotPreloadedBehavior::SILENT);
            ThreadSafePromise<void> reload_requested;
            TerminationNotificationGuardPromise tngp{reload_requested};
            #ifndef WITHOUT_GRAPHICS
            num_renderings = args_num_renderings;
            ui_focuses.clear();
            #endif
            remote_sites.set_allow_modify_local_user_count();

            SceneGraphConfig scene_graph_config{
                .max_distance_black = safe_stof(args.named_svalue("--max_distance_black", "200")) * meters,
                .small_aggregate_update_interval = safe_stoz(args.named_svalue("--small_aggregate_update_interval", "60")),
                .large_max_offset_deviation = safe_stof(args.named_svalue("--large_max_offset_deviation", "200")) * meters,
                #ifndef WITHOUT_GRAPHICS
                .renderable_hider = renderable_hider
                #endif
            };

            PhysicsEngineConfig physics_engine_config{{
                .dt = physics_dt * seconds,
                .control_fps = !args.has_named("--no_control_physics_fps"),
                .print_residual_time = args.has_named("--print_physics_residual_time"),
                // BVH
                .static_radius = (CompressedScenePos)(safe_stof(args.named_svalue("--static_radius", "20")) * meters),
                .bvh_max_size = (CompressedScenePos)(safe_stof(args.named_svalue("--bvh_max_size", "2")) * meters),
                // Collision/Friction misc.
                .max_extra_friction = safe_stof(args.named_svalue("--max_extra_friction", "0")),
                .max_extra_w = safe_stof(args.named_svalue("--max_extra_w", "0")),
                .avoid_burnout = !args.has_named("--no_avoid_burnout"),
                .no_slip = args.has_named("--no_slip"),
                .parking_brake_velocity = safe_stof(args.named_svalue("--parking_brake_velocity", "5")) * kph,
                .slow_velocity = safe_stof(args.named_svalue("--slow_velocity", "40")) * kph,
                // Friction
                .stiction_coefficient = safe_stof(args.named_svalue("--stiction_coefficient", "0.5")),
                .friction_coefficient = safe_stof(args.named_svalue("--friction_coefficient", "0.5")),
                .longitudinal_friction_steepness = safe_stof(args.named_svalue("--longitudinal_friction_steepness", "20")),
                .lateral_friction_steepness = safe_stof(args.named_svalue("--lateral_friction_steepness", "20")),
                // Collision
                .wheel_penetration_depth = safe_stof(args.named_svalue("--wheel_penetration_depth", "0.25")),
                .nsubsteps = safe_stoz(args.named_svalue("--nsubsteps", "8"))}};

            SceneConfig scene_config{
                #ifndef WITHOUT_GRAPHICS
                .render_config = render_config,
                #endif
                .scene_graph_config = scene_graph_config,
                .physics_engine_config = physics_engine_config};

            #ifndef WITHOUT_GRAPHICS
            OpenGLObjectFactory gpu_object_factory;
            CachingGpuObjectFactory caching_gpu_object_factory{gpu_object_factory};
            SceneNodeResources scene_node_resources{caching_gpu_object_factory};
            LockableKeyConfigurations key_configurations;
            LockableKeyDescriptions key_descriptions;
            LayoutConstraints layout_constraints;
            #else
            SceneNodeResources scene_node_resources;
            #endif
            ParticleResources particle_resources;
            TrailResources trail_resources;
            SurfaceContactDb surface_contact_db;
            BulletPropertyDb bullet_property_db;
            DynamicLightDb dynamic_light_db;
            
            // "load_scene" must be above "renderable_scenes", because the "RenderableScene" background
            // threads have lambda functions operating on the "load_scene.macro_recorder_" object.
            // In case of an exception in the main thread, destruction of "load_scene" must therefore happen
            // after the destruction of "renderable_scenes".
            std::unique_ptr<LoadScene> load_scene;
            ThreadSafeString next_scene_filename;
            {
                #ifndef WITHOUT_GRAPHICS
                RenderingResources rendering_resources{
                    "primary_rendering_resources",
                    render_config.anisotropic_filtering_level
                };
                rendering_resources.add_charset(ascii, ascii_chars());
                OpenGLVertexArrayRenderer gpu_vertex_array_renderer{rendering_resources, rendering_resources};
                RenderingContext primary_rendering_context{
                    .scene_node_resources = scene_node_resources,
                    .particle_resources = particle_resources,
                    .trail_resources = trail_resources,
                    .rendering_resources = rendering_resources,
                    .gpu_object_factory = caching_gpu_object_factory,
                    .gpu_vertex_array_renderer = gpu_vertex_array_renderer,
                    .z_order = 0
                };
                RenderingContextGuard rcg{ primary_rendering_context };

                RenderLogicGallery gallery;
                RenderableScenes renderable_scenes;
                #else
                RenderingResources rendering_resources{"primary_rendering_resources"};
                RenderingContext primary_rendering_context{
                    .scene_node_resources = scene_node_resources,
                    .particle_resources = particle_resources,
                    .trail_resources = trail_resources,
                    .rendering_resources = rendering_resources
                };
                RenderingContextGuard rcg{ primary_rendering_context };
                #endif
                AssetReferences asset_references;
                Translators translators{ asset_references, external_json_macro_arguments };
                PhysicsScenes physics_scenes;

                #ifdef WITHOUT_GRAPHICS
                std::function<void()> exit = [](){
                    lwarn() << "Exit not supported for dedicated servers";
                };
                #else
                std::function<void()> exit = [&render](){
                    render.request_window_close();
                };
                render.window().set_title(generate_window_title());
                #endif

                #ifdef WITHOUT_GRAPHICS
                index_generator->clear_temporaries();
                #endif
                remote_sites.set_user_status(UserTypes::ALL_REMOTE, UserStatus::INITIAL);
                remote_sites.set_user_status(UserTypes::ALL_LOCAL, UserStatus::LEVEL_LOADING);
                auto verbosity = MacroExecutorVerbosity::SILENT;
                if (args.has_named("--verbose")) {
                    verbosity |= MacroExecutorVerbosity::FUNCTIONS | MacroExecutorVerbosity::MACROS;
                }
                load_scene.reset(new LoadScene(
                    main_scene_filename,
                    next_scene_filename,
                    local_scene_level,
                    external_json_macro_arguments,
                    verbosity,
                    surface_contact_db,
                    bullet_property_db,
                    dynamic_light_db,
                    scene_config,
                    users,
                    remote_config_and_sites,
                    asset_references,
                    translators,
                    physics_scenes,
                    reload_requested,
                    #ifdef WITHOUT_GRAPHICS
                    *index_generator,
                    #else
                    render_set_fps,
                    button_states,
                    cursor_states,
                    scroll_wheel_states,
                    confirm_button_press,
                    key_configurations,
                    key_descriptions,
                    ui_focuses,
                    layout_constraints,
                    gallery,
                    renderable_scenes,
                    window_logic,
                    #endif
                    exit));

                #ifndef WITHOUT_GRAPHICS
                std::unique_ptr<Renderer> renderer;
                std::unique_ptr<JThread> render_future;
                if (!args.has_named("--no_render")) {
                    renderer = std::make_unique<Renderer>(render.generate_renderer(reload_requested));
                    render_future = render_thread(
                        args,
                        button_states,
                        key_configurations,
                        physics_scenes,
                        renderable_scenes,
                        *load_scene,
                        *renderer,
                        scene_config,
                        menu_logic);
                }
                #endif

                JThread loader_future_guard{loader_thread(
                    args,
                    remote_sites,
                    physics_scenes,
                    #ifndef WITHOUT_AUDIO
                    render_delay,
                    velocity_dt,
                    #endif
                    #ifndef WITHOUT_GRAPHICS
                    renderable_scenes,
                    #endif
                    *load_scene
                )};
                try {
                    #ifndef WITHOUT_GRAPHICS
                    main_func(
                        [&f0=ui_focuses[0]](uint32_t c32){
                            std::scoped_lock lock{ f0.edit_mutex };
                            if (f0.edit_focus.has_value()) {
                                auto& value = f0.edit_focus->value;
                                auto c8 = integral_cast<char>(c32);
                                if (std::isalpha(c8) || std::isdigit(c8)) {
                                    value += c8;
                                } else if ((c8 == '\b') && (!value.empty())) {
                                    value = value.substr(0, value.length() - 1);
                                }
                            }
                        },
                        button_states,
                        cursor_states,
                        scroll_wheel_states,
                        args_num_renderings,
                        renderer.get(),
                        input_config,
                        [&window_logic](){ window_logic.handle_events(); });
                    #else
                    linfo() << "Wait until reload required";
                    reload_requested.get();
                    linfo() << "Finished waiting until reload required";
                    #endif
                } catch (...) {
                    add_unhandled_exception(std::current_exception());
                }
                if (args.has_named_value("--write_loaded_resources")) {
                    scene_node_resources.write_loaded_resources(args.named_value("--write_loaded_resources"));
                }
                local_scene_level = load_scene->scene_level();
            }
            #ifndef WITHOUT_GRAPHICS
            ui_focuses.clear_focuses();
            #endif
            if (auto s = (std::string)next_scene_filename; !s.empty()) {
                linfo() << "Setting scene filename: \"" << s << '"';
                main_scene_filename = s;
            } else {
                linfo() << "Setting initial scene filename: \"" << initial_main_scene_filename << '"';
                main_scene_filename = initial_main_scene_filename;
            }
        }
        #ifndef WITHOUT_GRAPHICS
        ui_focuses.try_save();
        #endif
        // if (!TimeGuard::is_empty(std::this_thread::get_id())) {
        //     lerr() << "write svg";
        //     TimeGuard::write_svg(std::this_thread::get_id(), "/tmp/events.svg");
        // }
    } catch (const CommandLineArgumentError& e) {
        lerr() << e.what();
        return 1;
    } catch (const std::runtime_error& e) {
        lerr() << e.what();
        return 1;
    }
    if (unhandled_exceptions_occured()) {
        print_unhandled_exceptions();
        return 1;
    }
    PRINT_ALLOCATED();
    return 0;
}
