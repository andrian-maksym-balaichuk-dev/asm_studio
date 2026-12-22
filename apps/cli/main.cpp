#include <asmstudio/cli/Cli.h>

#include <exception>
#include <iostream>
#include <string_view>
#include <vector>

int main(int argc, char** argv)
{
	try
	{
		const std::vector<std::string_view> arguments(argv + 1, argv + argc);
		return asmstudio::cli::Main(arguments, std::cin, std::cout, std::cerr);
	}
	catch (const std::exception& error)
	{
		std::cerr << "error: " << error.what() << '\n';
		return asmstudio::cli::ExitFailure;
	}
}
