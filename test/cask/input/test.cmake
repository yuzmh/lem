# `input` gives one line after another without its end, and then `None`.
file(WRITE "${WORK}/cask.melo" "[cask]\nname = input\n")
file(WRITE "${WORK}/src/main.me" [=[
fn main() {
    print!("name? ");

    loop {
        match input() {
            Ok(Some(line)) => println!("<", &*line, ">"),
            Ok(None) => break,
            Err(_) => println!("wrong"),
        }
    }

    println!("end");
}
]=])
file(WRITE "${WORK}/lines" "lemon\r\nlime juice\n\nlast")

execute_process(COMMAND "${MELO}" run WORKING_DIRECTORY "${WORK}" INPUT_FILE "${WORK}/lines"
                RESULT_VARIABLE code OUTPUT_VARIABLE out TIMEOUT 100)

if(NOT code STREQUAL 0 OR NOT out STREQUAL "name? <lemon>\n<lime juice>\n<>\n<last>\nend\n")
  message(FATAL_ERROR "${code}: ${out}")
endif()
