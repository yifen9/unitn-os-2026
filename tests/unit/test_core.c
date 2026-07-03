#include <criterion/criterion.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "cook.h"
#include "csv.h"
#include "errors.h"
#include "menu.h"
#include "resources.h"
#include "restaurant.h"
#include "rng.h"
#include "scoring.h"

static void set_full_env(void)
{
    setenv("NUM_COOKS", "4", 1);
    setenv("NUM_WAITERS", "3", 1);
    setenv("MAX_CUSTOMERS", "10", 1);
    setenv("TOTAL_CUSTOMERS", "30", 1);
    setenv("MENU_FILE", "menu.csv", 1);
    setenv("RESOURCES_FILE", "resources.csv", 1);
    setenv("GAME_SPEED", "10", 1);
    setenv("RANDOM_SEED", "42", 1);
}

static int try_menu(const char *content)
{
    resource_pool_t pool;
    if (resources_load(&pool, "resources.csv") != RST_OK) {
        return -100;
    }
    const char *path = "/tmp/rst_unit_menu.csv";
    FILE *fp = fopen(path, "w");
    fputs(content, fp);
    fclose(fp);
    menu_t menu;
    int rc = menu_load(&menu, path, &pool);
    if (rc == RST_OK) {
        menu_destroy(&menu);
    }
    resources_destroy(&pool);
    remove(path);
    return rc;
}

static int try_resources(const char *content)
{
    const char *path = "/tmp/rst_unit_res.csv";
    FILE *fp = fopen(path, "w");
    fputs(content, fp);
    fclose(fp);
    resource_pool_t pool;
    int rc = resources_load(&pool, path);
    if (rc == RST_OK) {
        resources_destroy(&pool);
    }
    remove(path);
    return rc;
}

Test(rng, deterministic_sequence)
{
    rng_t a;
    rng_t b;
    rng_seed(&a, 42);
    rng_seed(&b, 42);
    for (int i = 0; i < 100; i++) {
        cr_assert_eq(rng_next(&a), rng_next(&b));
    }
}

Test(rng, different_seeds_diverge)
{
    rng_t a;
    rng_t b;
    rng_seed(&a, 1);
    rng_seed(&b, 2);
    cr_assert_neq(rng_next(&a), rng_next(&b));
}

Test(rng, between_bounds)
{
    rng_t r;
    rng_seed(&r, 7);
    for (int i = 0; i < 1000; i++) {
        int v = rng_between(&r, 3, 9);
        cr_assert(v >= 3 && v <= 9);
    }
    cr_assert_eq(rng_between(&r, 5, 5), 5);
    cr_assert_eq(rng_below(&r, 1), 0);
}

Test(scoring, dirty_penalty_known_values)
{
    cr_assert_eq(dirty_penalty(0, 1), 1);
    cr_assert_eq(dirty_penalty(2, 1), 4);
    cr_assert_eq(dirty_penalty(1, 3), 4);
    cr_assert_eq(dirty_penalty(3, 7), 24);
}

Test(scoring, served_contribution_known_values)
{
    cr_assert_eq(served_contribution(10, 0, 10), 10);
    cr_assert_eq(served_contribution(12, 5, 10), 6);
    cr_assert_eq(served_contribution(10, 10, 10), 0);
    cr_assert_eq(served_contribution(10, 15, 10), -5);
}

Test(scoring, leave_penalty_known_values)
{
    cr_assert_eq(leave_penalty(10, 10, 0), 35);
    cr_assert_eq(leave_penalty(12, 20, 3), 32);
}

Test(config, rejects_null_pointer)
{
    cr_assert_eq(config_load(NULL), RST_INVALID_PARAMETER);
}

Test(config, loads_valid_environment)
{
    setenv("NUM_COOKS", "4", 1);
    setenv("NUM_WAITERS", "3", 1);
    setenv("MAX_CUSTOMERS", "10", 1);
    setenv("TOTAL_CUSTOMERS", "30", 1);
    setenv("MENU_FILE", "menu.csv", 1);
    setenv("RESOURCES_FILE", "resources.csv", 1);
    setenv("GAME_SPEED", "10", 1);
    setenv("RANDOM_SEED", "42", 1);

    config_t cfg;
    cr_assert_eq(config_load(&cfg), RST_OK);
    cr_assert_eq(cfg.num_cooks, 4);
    cr_assert_eq(cfg.total_customers, 30);
    cr_assert_eq(cfg.seed, 42);
    cr_assert(cfg.game_speed > 9.9 && cfg.game_speed < 10.1);
}

Test(config, rejects_missing_parameter)
{
    setenv("NUM_COOKS", "4", 1);
    setenv("NUM_WAITERS", "3", 1);
    setenv("MAX_CUSTOMERS", "10", 1);
    setenv("TOTAL_CUSTOMERS", "30", 1);
    setenv("MENU_FILE", "menu.csv", 1);
    setenv("RESOURCES_FILE", "resources.csv", 1);
    setenv("GAME_SPEED", "10", 1);
    unsetenv("RANDOM_SEED");

    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_non_positive)
{
    setenv("NUM_COOKS", "0", 1);
    setenv("NUM_WAITERS", "3", 1);
    setenv("MAX_CUSTOMERS", "10", 1);
    setenv("TOTAL_CUSTOMERS", "30", 1);
    setenv("MENU_FILE", "menu.csv", 1);
    setenv("RESOURCES_FILE", "resources.csv", 1);
    setenv("GAME_SPEED", "10", 1);
    setenv("RANDOM_SEED", "42", 1);

    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(resources, parses_reference_file)
{
    resource_pool_t pool;
    cr_assert_eq(resources_load(&pool, "resources.csv"), RST_OK);
    cr_assert_eq(pool.count, 9);
    int burner = resource_index_by_name(&pool, "burner");
    cr_assert(burner >= 0);
    cr_assert_eq(pool.items[burner].total, 4);
    cr_assert_eq(pool.items[burner].clean_free, 4);
    cr_assert_eq(pool.items[burner].clean_time, 1);
    resources_destroy(&pool);
}

Test(resources, rejects_missing_file)
{
    resource_pool_t pool;
    cr_assert_eq(resources_load(&pool, "does_not_exist.csv"), RST_FILE_NOT_FOUND);
}

Test(menu, parses_requirements_with_quantities)
{
    resource_pool_t pool;
    cr_assert_eq(resources_load(&pool, "resources.csv"), RST_OK);
    menu_t menu;
    cr_assert_eq(menu_load(&menu, "menu.csv", &pool), RST_OK);
    cr_assert_eq(menu.count, 20);

    int burner = resource_index_by_name(&pool, "burner");
    int carbonara = -1;
    for (int i = 0; i < menu.count; i++) {
        if (strcmp(menu.items[i].name, "Carbonara") == 0) {
            carbonara = i;
        }
    }
    cr_assert(carbonara >= 0);
    cr_assert_eq(menu.items[carbonara].price, 12);
    cr_assert_eq(menu.items[carbonara].time, 15);

    int burner_qty = 0;
    for (int i = 0; i < menu.items[carbonara].req_count; i++) {
        if (menu.items[carbonara].reqs[i].resource_index == burner) {
            burner_qty = menu.items[carbonara].reqs[i].quantity;
        }
    }
    cr_assert_eq(burner_qty, 2);

    menu_destroy(&menu);
    resources_destroy(&pool);
}

Test(menu, rejects_requirement_over_total)
{
    resource_pool_t pool;
    cr_assert_eq(resources_load(&pool, "resources.csv"), RST_OK);
    const char *path = "/tmp/rst_over_menu.csv";
    FILE *fp = fopen(path, "w");
    cr_assert_not_null(fp);
    fprintf(fp, "name,price,time,requirements\nBigBurn,5,5,burner:5\n");
    fclose(fp);

    menu_t menu;
    cr_assert_eq(menu_load(&menu, path, &pool), RST_MALFORMED_FILE);
    resources_destroy(&pool);
    remove(path);
}

Test(menu, merges_duplicate_resource)
{
    resource_pool_t pool;
    cr_assert_eq(resources_load(&pool, "resources.csv"), RST_OK);
    const char *path = "/tmp/rst_dup_menu.csv";
    FILE *fp = fopen(path, "w");
    cr_assert_not_null(fp);
    fprintf(fp, "name,price,time,requirements\nDouble,5,5,burner;burner:1\n");
    fclose(fp);

    menu_t menu;
    cr_assert_eq(menu_load(&menu, path, &pool), RST_OK);
    int burner = resource_index_by_name(&pool, "burner");
    int entries = 0;
    int qty = 0;
    for (int i = 0; i < menu.items[0].req_count; i++) {
        if (menu.items[0].reqs[i].resource_index == burner) {
            entries++;
            qty = menu.items[0].reqs[i].quantity;
        }
    }
    cr_assert_eq(entries, 1);
    cr_assert_eq(qty, 2);

    menu_destroy(&menu);
    resources_destroy(&pool);
    remove(path);
}

Test(errors, every_code_has_a_message)
{
    for (int code = RST_OK; code <= RST_SYSTEM_ERROR; code++) {
        cr_assert_not_null(rst_strerror(code));
    }
    cr_assert_str_eq(rst_strerror(RST_OK), "ok");
    cr_assert_str_eq(rst_strerror(999), "unknown error");
}

Test(rng, below_zero_bound_is_zero)
{
    rng_t r;
    rng_seed(&r, 5);
    cr_assert_eq(rng_below(&r, 0), 0);
    cr_assert_eq(rng_between(&r, 8, 3), 8);
    cr_assert(rng_unit(&r) >= 0.0 && rng_unit(&r) < 1.0);
}

Test(csv, rejects_null_and_missing)
{
    FILE *fp = NULL;
    cr_assert_eq(csv_open(NULL, &fp), RST_INVALID_PARAMETER);
    cr_assert_eq(csv_open("resources.csv", NULL), RST_INVALID_PARAMETER);
    cr_assert_eq(csv_open("/no/such/file.csv", &fp), RST_FILE_NOT_FOUND);
    csv_row_t row;
    cr_assert_eq(csv_next(NULL, &row), RST_INVALID_PARAMETER);
}

Test(config, rejects_empty_value)
{
    set_full_env();
    setenv("NUM_COOKS", "", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_missing_num_waiters)
{
    set_full_env();
    unsetenv("NUM_WAITERS");
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_missing_max_customers)
{
    set_full_env();
    unsetenv("MAX_CUSTOMERS");
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_missing_total_customers)
{
    set_full_env();
    unsetenv("TOTAL_CUSTOMERS");
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_missing_menu_file)
{
    set_full_env();
    unsetenv("MENU_FILE");
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_missing_resources_file)
{
    set_full_env();
    unsetenv("RESOURCES_FILE");
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_bad_game_speed)
{
    set_full_env();
    setenv("GAME_SPEED", "0", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_non_numeric_seed)
{
    set_full_env();
    setenv("RANDOM_SEED", "xyz", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_non_numeric_int)
{
    set_full_env();
    setenv("NUM_COOKS", "abc", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_non_numeric_game_speed)
{
    set_full_env();
    setenv("GAME_SPEED", "abc", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(resources, rejects_overlong_name)
{
    cr_assert_eq(
        try_resources("resource,quantity,clean_time\n"
                      "ThisResourceNameIsFarTooLongToFitInsideTheFixedSizeBufferWeGaveItHere,3,2\n"),
        RST_MALFORMED_FILE);
}

Test(config, rejects_overlong_path)
{
    set_full_env();
    char big[400];
    memset(big, 'a', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    setenv("MENU_FILE", big, 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(menu, rejects_bad_header)
{
    cr_assert_eq(try_menu("a,b,c,d\nX,5,5,pan\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_bad_price)
{
    cr_assert_eq(try_menu("name,price,time,requirements\nX,abc,5,pan\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_bad_time)
{
    cr_assert_eq(try_menu("name,price,time,requirements\nX,5,abc,pan\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_unknown_resource)
{
    cr_assert_eq(try_menu("name,price,time,requirements\nX,5,5,unicorn\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_wrong_field_count)
{
    cr_assert_eq(try_menu("name,price,time,requirements\nX,5,5\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_bad_requirement_quantity)
{
    cr_assert_eq(try_menu("name,price,time,requirements\nX,5,5,pan:abc\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_no_rows)
{
    cr_assert_eq(try_menu("name,price,time,requirements\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_overlong_name)
{
    cr_assert_eq(
        try_menu("name,price,time,requirements\n"
                 "ThisDishNameIsWayTooLongToFitInsideTheFixedBufferWeReservedForItXYZ,5,5,pan\n"),
        RST_MALFORMED_FILE);
}

Test(resources, rejects_bad_header)
{
    cr_assert_eq(try_resources("a,b,c\npan,3,2\n"), RST_MALFORMED_FILE);
}

Test(resources, rejects_bad_quantity)
{
    cr_assert_eq(try_resources("resource,quantity,clean_time\npan,abc,2\n"), RST_MALFORMED_FILE);
}

Test(resources, rejects_zero_quantity)
{
    cr_assert_eq(try_resources("resource,quantity,clean_time\npan,0,2\n"), RST_MALFORMED_FILE);
}

Test(resources, rejects_bad_clean_time)
{
    cr_assert_eq(try_resources("resource,quantity,clean_time\npan,3,abc\n"), RST_MALFORMED_FILE);
}

Test(resources, rejects_wrong_field_count)
{
    cr_assert_eq(try_resources("resource,quantity,clean_time\npan,3\n"), RST_MALFORMED_FILE);
}

Test(resources, rejects_no_rows)
{
    cr_assert_eq(try_resources("resource,quantity,clean_time\n"), RST_MALFORMED_FILE);
}

Test(resources, rejects_malformed_row_after_valid)
{
    cr_assert_eq(try_resources("resource,quantity,clean_time\npan,3,2\nbad,notint,1\n"),
                 RST_MALFORMED_FILE);
}

Test(resources, skips_blank_lines)
{
    cr_assert_eq(try_resources("resource,quantity,clean_time\n\npan,3,2\n\n"), RST_OK);
}

Test(config, rejects_empty_game_speed)
{
    set_full_env();
    setenv("GAME_SPEED", "", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_empty_seed)
{
    set_full_env();
    setenv("RANDOM_SEED", "", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(config, rejects_empty_menu_file)
{
    set_full_env();
    setenv("MENU_FILE", "", 1);
    config_t cfg;
    cr_assert_neq(config_load(&cfg), RST_OK);
}

Test(sim, sleep_handles_edge_values)
{
    restaurant_t world;
    memset(&world, 0, sizeof(world));
    world.cfg.game_speed = 10.0;
    sim_sleep(&world, 0);
    sim_sleep(&world, -5);
    world.cfg.game_speed = 1000000000.0;
    sim_sleep(&world, 1);
}

Test(cook, enqueue_rejects_when_full)
{
    restaurant_t world;
    memset(&world, 0, sizeof(world));
    world.cfg.total_customers = 1;
    cook_t cook;
    cr_assert_eq(cook_init(&cook, &world, 0, 1), RST_OK);
    int cap = 1 * RST_MAX_ORDER + 1;
    for (int i = 0; i < cap; i++) {
        cr_assert_eq(cook_enqueue(&cook, 0, 0, 5), RST_OK);
    }
    cr_assert_eq(cook_enqueue(&cook, 0, 0, 5), RST_RESOURCE_UNAVAILABLE);
    cook_destroy(&cook);
}

Test(menu, rejects_missing_file)
{
    resource_pool_t pool;
    cr_assert_eq(resources_load(&pool, "resources.csv"), RST_OK);
    menu_t menu;
    cr_assert_eq(menu_load(&menu, "/no/such/menu.csv", &pool), RST_FILE_NOT_FOUND);
    resources_destroy(&pool);
}

Test(menu, rejects_empty_requirements)
{
    cr_assert_eq(try_menu("name,price,time,requirements\nX,5,5,\n"), RST_MALFORMED_FILE);
}

Test(menu, rejects_too_many_requirements)
{
    const char *rpath = "/tmp/rst_many_res.csv";
    FILE *rf = fopen(rpath, "w");
    fputs("resource,quantity,clean_time\n", rf);
    for (int i = 0; i < 13; i++) {
        fprintf(rf, "res%d,3,1\n", i);
    }
    fclose(rf);
    resource_pool_t pool;
    cr_assert_eq(resources_load(&pool, rpath), RST_OK);

    const char *mpath = "/tmp/rst_many_menu.csv";
    FILE *mf = fopen(mpath, "w");
    fputs("name,price,time,requirements\n"
          "Big,5,5,res0;res1;res2;res3;res4;res5;res6;res7;res8;res9;res10;res11;res12\n",
          mf);
    fclose(mf);

    menu_t menu;
    cr_assert_eq(menu_load(&menu, mpath, &pool), RST_MALFORMED_FILE);
    resources_destroy(&pool);
    remove(rpath);
    remove(mpath);
}
