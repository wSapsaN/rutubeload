#include <iostream>
#include <fstream>
#include <unistd.h>
#include <getopt.h>

#include "headerurl.hpp"
#include "net_tools.hpp"
#include "progress_bar.hpp"
#include "speed_test.hpp"

bool starts_with(const std::string& str, const std::string& prefix) {
  if (prefix.size() > str.size()) return false;
  return str.rfind(prefix, 0) == 0;
}

void help()
{
  printf("Parametrs:\n");
  printf("-l --link\tThis should be a link to a video.\n");
  printf("-f --file\tSpecifies the name under which to save the video file.\n");
  printf("\t\tIf you do not specify a parameter to save the file, the file name will be: file.ts.\n");

  printf("\nExample call:\n");
  printf("\t$ rutubeload -l <link to video> # this command saved video in file.ts\n");
  printf("\t$ rutubeload -l <link to video> -f video # this saved video in video.ts\n");
}

void pars_resolution(std::vector<std::string> &quality, const std::string &res)
{
  std::string tmp;
  std::string resolution = "RESOLUTION=";
  bool resolution_scrap  = false;
  bool nextLineFlag      = false;

  for (size_t i = 0; i < res.size(); i++)
  {
    if (nextLineFlag)
    {
      if (res[i] == '#')
      {
        nextLineFlag = false;
      }
      continue;
    }

    if (resolution_scrap)
    {
      if (res[i] == ' ' || res[i] == '\n')
      {
        resolution_scrap = false;

        if (!quality.empty() && tmp == quality.back())
        {
          nextLineFlag = true;
          tmp = "";
          continue;
        }

        quality.push_back(tmp);
        tmp = "";
      }
      tmp += res[i];
      continue;
    }
    
    tmp += res[i];
    if (tmp[0] != 'R') tmp = "";
    if (tmp == resolution)
    {
      tmp = "";
      resolution_scrap = true;
      continue;
    } if (tmp.size() > resolution.size()) tmp = "";
    
  }
}

std::string get_last_n_chars(const std::string& s, size_t n) {
  if (s.empty() || n == 0) return "";
  
  if (s.size() <= n) return s;

  return s.substr(s.size() - n, n);
}

void ret_dns(const std::string &link, std::string &dns)
{
  unsigned count_slesh = 0;
  bool dump_f = false;
  for (size_t i = 0; i < link.size(); i++)
  {
    
    if (dump_f) {
      if (link[i] == '/') break;

      dns += link[i];
      continue;
    }

    if (link[i] == '/') count_slesh++;
    if (count_slesh == 2) dump_f = true;
  }
  
}

void pars_linkResolution(std::vector<std::string> &link, const std::string &res)
{
  bool nextLine = false;
  std::string tmp = "";

  for (size_t i = 0; i < res.size(); i++)
  {
    if (nextLine)
    {
      if (res[i] == '\n') nextLine = false;
      continue;
    }
    
    if (res[i] == '#') nextLine = true;

    if (res[i] == '\n' && !tmp.empty())
    {
      if (!link.empty() && get_last_n_chars(link.back(), 11) == get_last_n_chars(tmp, 11))
      {
        /*
          Links to chunks of the same quality are usually provided in pairs. 
          However, I believe it is important to verify how quickly the video downloads.
          For this reason, the connection speed to the hosts via TCP is tested here.
        */

        std::string dns1, dns2;
        ret_dns(link.back(), dns1);
        ret_dns(tmp, dns2);

        int server1 = tcp_ping(dns1.c_str(), 443, 2000);
        int server2 = tcp_ping(dns2.c_str(), 443, 2000);
        
        if (server1 > server2)
        {
          link.pop_back();
          link.push_back(tmp);
        }

        tmp = "";
        continue;
      }
      
      link.push_back(tmp);
      tmp = "";
    }

    tmp += res[i];
    if (tmp[0] != 'h') tmp = "";

  }
  
}

std::string resolution(std::string res)
{
  // функция которая сортирует отдельно разрешение и ссылки по разным векторам
  // на разрешение, в которых уже по запросу отдаются чанки

  std::vector<std::string> quality;
  std::vector<std::string> links;

  pars_resolution(quality, res);
  pars_linkResolution(links, res);

  unsigned select;
  std::cout << "Select line: " << std::endl; // выбираем одно из доступных качеств
  for (size_t i = 0; i < quality.size(); i++)
  {
    std::cout << "[" << i << "]" << " " << quality[i] << " " << links[i] << std::endl;
  }
  std::cout << std::endl;

  while (1)
  {
    std::cout << "Select resolution: ";
    std::cin >> select;

    if (select >= links.size())
    {
      std::cout << "\rThe selected resolution does not exist." << std::endl;
      std::cout << "Try again or exit via Ctrl+C." << std::endl;
      
      continue;
    }
    
    return links[select]; // возвращаем ссылку которая ведет на чанки
  }
}

void run(
  std::string link,
  std::string filename
)
{
  // ссылка на видео, в "поделиться" береться ссылка и отправляется программе
  // UrlsSP url("https://rutube.ru/video/a74cc290c346028ad2a3889b146814d1/?r=wd"); 
  UrlsSP url(link);
  
  std::string m3u = requests(url.api_url()); // здесь мы получаем список json
  std::string link_to = parser_m3u(m3u); // потом мы вытягиваем ссылку по ключу m3u8
  
  // в ссылке плейлиста другие ссылки, которые указывают на качество.
  // После выбора качества отдаються ссылки на чанки по запросу
  std::string res = requests(link_to);
  std::string chunksLink = resolution(res); // разделяем ссылки и не нужные строки, в конце выбираем
  // качество и возвращаем одну ссылку.

  std::string chunks = requests(chunksLink); // здесь хранятся все чанки выбранного качества

  URL setupCHUNKlink(chunks); // сортируем не нужное
  
  int last_positionTrigger = setupCHUNKlink.count_charset(chunksLink, '/'); // считаем по слешу
  std::string result = setupCHUNKlink.pop_afterCHarBYnum('/', last_positionTrigger, chunksLink); // обрезаем не нужное

  std::vector<std::string> done_link = setupCHUNKlink.total_linkTOchunk(result);

  ProgressOptional poptional;

  // int count_timeout = 0;
  int size_links = done_link.size();
  if (filename != "file.ts") filename += ".ts";
  std::ofstream out(filename, std::ios::app);
  for (int i = 0; i < size_links; i++)
  {
    std::string data = requests(done_link[i]);
    
    if (out.is_open()) out << data;
    progress(size_links, (i+1), poptional);
  }

  out.close();
  
  std::cout << "\nData saved to " << filename << std::endl;
}

int main(int argc, char* argv[])
{
  if (argc == 1)
  {
    help();
    exit(0);
  }

  std::string filename = "file.ts";
  std::string link = "";

  static option long_option[] = {
    {"file", required_argument, nullptr, 'f'},
    {"link", required_argument, nullptr, 'l'},
    {"help", no_argument, nullptr, 'h'},
    { NULL, 0, NULL, 0}
  };

  int rez = 0;
  // opterr = 0;
  while ((rez = getopt_long(argc, argv, "f:l:h", long_option, NULL)) != -1)
  {
    switch (rez)
    {
    case 'f':
      if (optarg) filename = optarg; 
      break;
    case 'l':
      if (optarg) link = optarg;
      break;
    case 'h':
      help();
      return EXIT_FAILURE;
    default:
      break;
    }
  }

  if (link.empty())
  {
    fprintf(stderr, "Link is empty.\n");
    fprintf(stderr, "Use the --help or -h flag for reference.\n");
    return EXIT_FAILURE;
  }

  if (!starts_with(link, "https://rutube.ru/video/"))
  {
    fprintf(stderr, "Invalid url");
    return EXIT_FAILURE;
  }
  
  // printf("File name: %s\n", filename.c_str());
  // printf("Link: %s\n", link.c_str());

  run(link, filename);

  return 0;
}
