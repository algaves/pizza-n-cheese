# The assets that the web page carries. Of the buildings' pictures, only those
# that assets/level.txt needs: all of them would be most of the download.

# Sets out to true if nothing of the set is missing; containers and hangars have
# no awnings.
function(is_whole_set out set)
    set(whole TRUE)
    foreach(part roof wallS wallE wallN wallW awning)
        if(NOT EXISTS ${set}_${part}.png AND
           NOT "${set}_${part}" MATCHES "/(containers|hangar)[^/]*_awning$")
            set(whole FALSE)
        endif()
    endforeach()
    set(${out} ${whole} PARENT_SCOPE)
endfunction()

# Sets out to the names of the picture sets, such as house_teal_W, that the
# level's buildings use: each one's own or its stand-in's, nearest to its angle.
function(find_building_sets out level looks pictures)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${level} ${looks})
    # A row's first line: {"dock_navy", 150.0f, 90.0f, 2, WAREHOUSE_GREEN,
    file(STRINGS ${looks} rows REGEX "^    {\"[a-z_]+\", ")
    foreach(row IN LISTS rows)
        if(row MATCHES "\"([a-z_]+)\", [^A-Z]* ([A-Z_]+),")
            set(own "${CMAKE_MATCH_1}")
            string(TOLOWER "${CMAKE_MATCH_2}" drawn_as_${own})
            foreach(suffix "" _W _N _E)
                is_whole_set(whole ${pictures}/${own}${suffix})
                if(whole AND NOT row MATCHES "NULL")
                    set(drawn_as_${own} ${own})
                endif()
            endforeach()
        endif()
    endforeach()

    set(sets)
    file(STRINGS ${level} lines REGEX "^[ \t]*building[ \t]+[a-z]")
    foreach(line IN LISTS lines)
        string(REGEX MATCH "building[ \t]+([a-z_]+)" unused "${line}")
        set(name "${drawn_as_${CMAKE_MATCH_1}}")
        if(NOT name)
            message(FATAL_ERROR "Unknown building in ${level}: ${line}")
        endif()
        set(angle 0)
        if(line MATCHES "^[^#]*angle[ \t]+([0-9]+)")
            set(angle ${CMAKE_MATCH_1})
        endif()
        # As pc_choose_building_turn
        set(least 360)
        set(best)
        set(turn 0)
        foreach(suffix "" _W _N _E)
            math(EXPR left "(${angle} - ${turn} + 540) % 360 - 180")
            set(away ${left})
            if(left LESS 0)
                math(EXPR away "0 - ${left}")
            endif()
            is_whole_set(whole ${pictures}/${name}${suffix})
            if(whole AND
               (away LESS least OR (away EQUAL least AND left LESS 0)))
                set(least ${away})
                set(best ${name}${suffix})
            endif()
            math(EXPR turn "${turn} + 90")
        endforeach()
        list(APPEND sets ${best})
    endforeach()
    list(REMOVE_DUPLICATES sets)
    set(${out} "${sets}" PARENT_SCOPE)
endfunction()

# Sets out to the pictures of the level's cast, such as person_kid_run.png:
# those of its "people" line, or the default cast, read from usual[] in
# level_statement.c. Without the line there are no people.
function(find_people_pictures out level statement pictures)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${level} ${statement})
    set(files)
    file(STRINGS ${level} lines REGEX "^[ \t]*people[ \t]+[0-9]+")
    set(count 0)
    foreach(line IN LISTS lines) # the last one counts
        string(REGEX REPLACE "#.*" "" line "${line}")
        string(REGEX MATCH "people[ \t]+([0-9]+)" unused "${line}")
        set(count ${CMAKE_MATCH_1})
        string(REGEX REPLACE "^[ \t]*people[ \t]+[0-9]+" "" rest "${line}")
        string(REGEX MATCHALL "[a-z_]+" cast "${rest}")
    endforeach()
    if(count GREATER 0)
        if(NOT cast)
            file(READ ${statement} code)
            string(REGEX MATCH "usual\\[\\] = {[^}]*}" usual "${code}")
            string(REGEX MATCHALL "PC_PERSON_[A-Z_]+[A-Z]" names "${usual}")
            foreach(name IN LISTS names)
                string(REPLACE "PC_PERSON_" "" name ${name})
                if(NOT name STREQUAL "KIND")
                    string(TOLOWER ${name} name)
                    list(APPEND cast ${name})
                endif()
            endforeach()
            if(NOT cast)
                message(FATAL_ERROR "No default cast found in ${statement}")
            endif()
        endif()
        set(names person_shadow.png)
        foreach(name IN LISTS cast)
            list(APPEND names person_${name}.png person_${name}_run.png
                person_${name}_beach.png)
        endforeach()
        foreach(name IN LISTS names)
            if(EXISTS ${pictures}/${name})
                list(APPEND files ${name})
            endif()
        endforeach()
    endif()
    set(${out} "${files}" PARENT_SCOPE)
endfunction()

# Sets out to the options that pack them, at /assets.
function(list_web_assets out assets looks)
    set(files)
    file(GLOB entries CONFIGURE_DEPENDS ${assets}/*)
    foreach(entry IN LISTS entries)
        get_filename_component(name ${entry} NAME)
        if(name STREQUAL "sprites" OR name STREQUAL "icons")
            # One by one: the people are chosen below.
            file(GLOB pictures_of CONFIGURE_DEPENDS ${entry}/*)
            foreach(picture IN LISTS pictures_of)
                get_filename_component(file ${picture} NAME)
                if(NOT file MATCHES "^person_")
                    list(APPEND files
                        "SHELL:--preload-file ${picture}@/assets/${name}/${file}")
                endif()
            endforeach()
        elseif(NOT name STREQUAL "buildings" AND NOT name STREQUAL "favicon")
            list(APPEND files "SHELL:--preload-file ${entry}@/assets/${name}")
        endif()
    endforeach()
    # Of the people's pictures, the cast's alone.
    find_people_pictures(people ${assets}/level.txt
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../src/game/level_statement.c
        ${assets}/sprites)
    # And the player's own, either courier, who is in no cast, and the
    # customers', who need no walk.
    foreach(name person_shadow person_courier_woman person_courier_woman_run
            person_courier_woman_free person_courier_woman_free_run
            person_courier_woman_van
            person_courier_woman_stack person_courier_woman_stack_run
            person_courier_woman_tower person_courier_woman_tower_run
            person_courier_man person_courier_man_run
            person_courier_man_free person_courier_man_free_run
            person_courier_man_van
            person_courier_man_stack person_courier_man_stack_run
            person_courier_man_tower person_courier_man_tower_run
            person_shopper_catch person_parasol_catch person_student_catch
            person_sunhat_catch person_twopiece_catch person_strawhat_catch)
        if(EXISTS ${assets}/sprites/${name}.png)
            list(APPEND people ${name}.png)
        endif()
    endforeach()
    list(REMOVE_DUPLICATES people)
    foreach(file IN LISTS people)
        list(APPEND files
            "SHELL:--preload-file ${assets}/sprites/${file}@/assets/sprites/${file}")
    endforeach()
    find_building_sets(sets ${assets}/level.txt ${looks} ${assets}/buildings)
    foreach(set IN LISTS sets)
        foreach(part roof awning wallS wallE wallN wallW)
            set(name buildings/${set}_${part}.png)
            if(EXISTS ${assets}/${name})
                list(APPEND files
                    "SHELL:--preload-file ${assets}/${name}@/assets/${name}")
            endif()
        endforeach()
    endforeach()
    set(${out} "${files}" PARENT_SCOPE)
endfunction()
