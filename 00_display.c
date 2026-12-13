// apt install libglfw3-dev
// gcc display.c -o display -lglfw -lGL -lm

#include <GLFW/glfw3.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>

#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>

#include <math.h>

#define WIDTH  640
#define HEIGHT 480
#define COMP 3


typedef struct __attribute__((packed)) {
    uint16_t bfType;
    uint32_t bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;
} t_bmp_fileheader;

typedef struct __attribute__((packed)) {
    uint32_t biSize;
    int32_t  biWidth;
    int32_t  biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    uint32_t biCompression;
    uint32_t biSizeImage;
    int32_t  biXPelsPerMeter;
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportant;
} t_bmp_infoheader;

typedef struct {
    void *ptr;
    size_t size;
    t_bmp_fileheader *fileheader;
    t_bmp_infoheader *infoheader;
    void * data;
} t_image;






// Functions
//-----------------------------------------------------




void invalidateImage(t_image *image) {
    if (image == NULL)
        return;

    free(image->ptr);

    image->ptr = NULL;
    image->size = 0;
    image->fileheader = NULL;
    image->infoheader = NULL;
    image->data = NULL;
}

//copies a file into the memory
//@param filename the filename to be read
//@return object containig pointer and size of the memory segment
t_image readFileToMemory(const char * filename){
  FILE *fp = fopen(filename, "rb"); 
  
  if(fseek(fp,0L, SEEK_END) != 0){
    //fprintf(stderr, "fseek failed\n");
    printf("fseek failed\n");
    fclose(fp);
    exit(1);
  }
  t_image mm;
  
  mm.size = ftell(fp);
  rewind(fp);
  mm.ptr = malloc(mm.size);
  fread(mm.ptr, mm.size, 1, fp);
  mm.fileheader = (t_bmp_fileheader *) mm.ptr;
  mm.infoheader = (t_bmp_infoheader *) (mm.ptr + 14);
  mm.data = mm.ptr + mm.fileheader->bfOffBits;
  
  fclose(fp);
  return mm;
}

void printImageInfo(t_image *image){
  printf("BITMAPFILEHEADER\n");
  printf("Offset: 0x00 Byte: 2 bfType : %x\n", image->fileheader->bfType);
  printf("Offset: 0x02 Byte: 4 bfSize : 0x%x\n",  image->fileheader->bfSize);
  printf("Offset: 0x06 Byte: 2 bfReserved1 : 0x%x\n", image->fileheader->bfReserved1);
  printf("Offset: 0x08 Byte: 2 bfReserved2 : 0x%x\n", image->fileheader->bfReserved2);
  printf("Offset: 0x0A Byte: 4 bfOffBits : 0x%x\n", image->fileheader->bfOffBits);

  printf("BITMAPINFOHEADER\n");  
  printf("Offset: 0x0E Byte: 4 biSize : 0x%x\n", image->infoheader->biSize);
  printf("Offset: 0x12 Byte: 4 biWidth : 0x%x (%u)\n", image->infoheader->biWidth, image->infoheader->biWidth);
  printf("Offset: 0x16 Byte: 4 biHeight : 0x%x (%d)\n", image->infoheader->biHeight, image->infoheader->biHeight);
  printf("Offset: 0x1A Byte: 2 biPlanes : 0x%x\n", image->infoheader->biPlanes);
  printf("Offset: 0x1C Byte: 2 biBitCount : 0x%x\n", image->infoheader->biBitCount);
  printf("Offset: 0x1E Byte: 4 biCompression : 0x%x\n", image->infoheader->biCompression);
  printf("Offset: 0x22 Byte: 4 biSizeImage : 0x%x\n", image->infoheader->biSizeImage);
  printf("Offset: 0x26 Byte: 4 biXPelsPerMeter : 0x%x\n", image->infoheader->biXPelsPerMeter);
  printf("Offset: 0x2A Byte: 4 biYPelsPerMeter : 0x%x\n", image->infoheader->biYPelsPerMeter);
  printf("Offset: 0x2E Byte: 4 biClrUsed : 0x%x\n", image->infoheader->biClrUsed);
  printf("Offset: 0x32 Byte: 4 biClrImportant : 0x%x\n",image->infoheader->biClrImportant); 
}

// Original File into Shared Memory

void original_shm_einlesen(size_t height, size_t width, const t_image *image){
  int fd_imageOriginal = shm_open("/shm_fd_imageOriginal", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageOriginal, width * height * COMP);
  unsigned char (*imageOriginal)[width][COMP] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageOriginal, 0);

  const uint8_t *src = (const uint8_t *)image->data;
  size_t reihe_imageOriginal = width * COMP + (4 - (width * COMP) % 4) % 4;

  for (size_t y = 0; y < height; y++) {
    const uint8_t *src_row = src + y * reihe_imageOriginal;
    for (size_t x = 0; x < width; x++) {
        imageOriginal[y][x][0] = src_row[x * 3 + 0]; // B
        imageOriginal[y][x][1] = src_row[x * 3 + 1]; // G
        imageOriginal[y][x][2] = src_row[x * 3 + 2]; // R
    }
  }
}

// aus DOku
// https://www.geeksforgeeks.org/dsa/program-change-rgb-color-model-hsv-color-model/
double rgb_to_hsv(unsigned char b_char, unsigned char g_char, unsigned char r_char)
{

    // R, G, B values are divided by 255
    // to change the range from 0..255 to 0..1
    double r = r_char / 255.0;
    double g = g_char / 255.0;
    double b = b_char / 255.0;

    // h, s, v = hue, saturation, value
    double cmax = fmax(r, fmax(g, b)); // maximum of r, g, b
    double cmin = fmin(r, fmin(g, b)); // minimum of r, g, b
    double diff = cmax - cmin; // diff of cmax and cmin.
    double h = -1, s = -1;

    // if cmax and cmax are equal then h = 0
    if (cmax == cmin)
        h = 0;

    // if cmax equal r then compute h
    else if (cmax == r)
        h = fmod(60 * ((g - b) / diff) + 360, 360);

    // if cmax equal g then compute h
    else if (cmax == g)
        h = fmod(60 * ((b - r) / diff) + 120, 360);

    // if cmax equal b then compute h
    else if (cmax == b)
        h = fmod(60 * ((r - g) / diff) + 240, 360);

    // if cmax equal zero
    if (cmax == 0)
        s = 0;
    else
        s = (diff / cmax) * 100;

    // compute v
    double v = cmax * 100;

    if (s <= 25.0 || v <= 25.0) // Schwarz, grau, weiß entfernt
        h = -1.0;
    
    return h;
}


// Grayscale: Blau, Grün, Rot, Gelb

void bgrg_shm_einlesen(size_t height, size_t width){
  int fd_imageOriginal = shm_open("/shm_fd_imageOriginal", O_CREAT | O_RDWR, 0666);
  unsigned char (*imageOriginal)[width][COMP] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageOriginal, 0);
  int fd_imageBGRG = shm_open("/shm_fd_imageBGRG", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageBGRG, width * height * (COMP+1));
  unsigned char (*imageBGRG)[width] = mmap(NULL, width * height * (COMP+1), PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBGRG, 0);
  
  int wert = 0;
  double h = 0;

  for (int i = 0; i < 4; i++){
    for (size_t y = 0; y < height; y++) {
      for (size_t x = 0; x < width; x++) {
        h = rgb_to_hsv(imageOriginal[y][x][0], imageOriginal[y][x][1], imageOriginal[y][x][2]);
        wert = 0;
        if (h >= 0){
          switch (i){
          case 0:
                if (h >= 200.0 && h <= 260.0) // Bereich Blau
                  wert = 255;
                break;
          case 1: 
                if (h >= 90.0 && h <= 150.0) // Bereich Grün
                  wert = 255;
                break;
          case 2: 
                if (h >= 340.0 || h <= 20.0) // Bereich Rot
                  wert = 255;
                break;
          case 3: 
                if (h >= 40.0 && h <= 70.0) // Bereich Gelb
                  wert = 255;
                break;
          }
          imageBGRG[y+i*height][x] = wert;
        }
      }
    }

  }
}

void allgemein_filter_vorlage_funktion(const char *new_image_sh_mem, unsigned char toBeChangedImage[hight][width], size_t hight, size_t width, int wanted_filter_array[3][3])
{
  unsigned char sum = 0;
  //unsigned char new_image[hight -2][width -2];

  // shm mappen für new image
  int fd = shm_open(new_image_sh_mem, O_CREAT | O_RDWR, 0666);
  ftruncate(fd, (height - 2) * (width - 2)); // https://oifans.cn/docs/c11/n1570.html?utm_source=chatgpt.com#6.5.6    6.5.6 Punkt 10 ist erklärung für den zugriff auf 2d array mit dem y als pointer 
  unsigned char (*new_image)[width - 2] = mmap(NULL, (height - 2) * (width - 2), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  //
  
  for (size_t y = 0; y < height - 2; y++)  // hautpschleife bild y
    {
    for (size_t x = 0; x < width - 2; x++)  // hauptschleife bild x
      {
        
      for (size_t y_f = 0; y_f < 3; y_f++)  // filter schleife bild y
        {
        for (size_t x_f = 0; x_f < 3; x_f++)  // filter schleife bild x
          {
          //onenote erklärung verwenden
          sum +=  toBeChangedImage[y_f + y][x_f + x] * wanted_filter_array[y_f][x_f]; // 1step: aktuelles pixel mal pixel im filter rechnen  und // 2ter step: summe von multiplizieren bereich berechnen
          }
        }
      new_image[y][x] = sum;  // den pixel um den der filter läuft also mittelpixel siehe onenote als neues pixel setzen in neues bild mit summe des filters!
      sum = 0;
    }
  
  }
}


int gaussian_blur_filter_array[3][3] = {
    {1, 2, 1},
    {2, 4, 2},
    {1, 2, 1}
};

int edgeDetection_blur_filter_array[3][3] ={
    {-1, -1, -1},
    {-1,  8, -1},
    {-1, -1, -1}
};



int main(void) {
  //https://www.glfw.org/docs/latest/quick.html
  if (!glfwInit()) return -1;

  GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, "Framebuffer", NULL, NULL);
  if (!window) {
      glfwTerminate();
      return -1;
  }

  glfwMakeContextCurrent(window);
  glfwSwapInterval(1); // vsync
  
  //https://esahubble.org/images/heic1509a/
  clock_t start = clock();
  t_image image = readFileToMemory("heic1509a.bmp");

  printImageInfo(&image);

  clock_t end = clock();
  float seconds = (float)(end - start) / CLOCKS_PER_SEC;
  printf("time: %f\n",seconds);
  
  size_t biWidth = image.infoheader->biWidth;
  size_t biHeight = image.infoheader->biHeight;
  
  if(image.infoheader->biBitCount != 24 || image.infoheader->biCompression != 0){
    printf("unsupported\n");
    invalidateImage(&image);
    exit(3);
  }

  original_shm_einlesen(biHeight, biWidth, &image);

  bgrg_shm_einlesen(biHeight, biWidth);

// muss richtig aufgerufen werden:
/*
  int fd_imageBlauBlur = shm_open("/shm_fd_imageBlur", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageBlauBlur, width * height * (COMP+1));
  unsigned char (*imageBlur)[width] = mmap(NULL, width * height * (COMP+1), PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBGRG, 0);

  int fd_imageBGRG = shm_open("/shm_fd_imageBGRG", O_CREAT | O_RDWR, 0666);
  unsigned char (*imageBGRG)[width] = mmap(NULL, width * height * (COMP+1), PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBGRG, 0);

  allgemein_filter_vorlage_funktion(fd_imageBlauBlur, fd_imageBGRG, biHeight, biWidth, gaussian_blur_filter_array);
*/


  int fd_imageBGRG = shm_open("/shm_fd_imageBGRG", O_CREAT | O_RDWR, 0666);
  unsigned char (*imageBGRG)[biWidth] = mmap(NULL, biWidth * biHeight * (COMP+1), PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBGRG, 0);

  unsigned char *gelbes_bild = &imageBGRG[biHeight*3][0];

  // Wichtig für 2D-Arrays ohne BMP-Zeilen-Padding:
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

  while (!glfwWindowShouldClose(window)) {

    int fbw, fbh;
    glfwGetFramebufferSize(window, &fbw, &fbh);
    glViewport(0, 0, fbw, fbh);

    glRasterPos2f(-1.0f, -1.0f);
    glPixelZoom((float)fbw / biWidth, (float)fbh / biHeight);

    glDrawPixels(biWidth, biHeight, GL_LUMINANCE, GL_UNSIGNED_BYTE, gelbes_bild);

    glfwSwapBuffers(window);
    glfwPollEvents();
  }
  /*
  while (!glfwWindowShouldClose(window)) {

    int fbw, fbh;
    glfwGetFramebufferSize(window, &fbw, &fbh);
    glViewport(0, 0, fbw, fbh);

    //as we only support bottom->top bmp: start from -1/-1 and draw to 0/0 
    //setting this to -1/1 +  setting the pigelzoom to -1*fbh would invert it
    //https://learnopengl.com/Getting-Started/Coordinate-Systems
    glRasterPos2f(-1.0f, -1.0f);
    glPixelZoom((float)fbw / biWidth, (float)fbh / biHeight);
    //https://docs.gl/gl3/glDrawPixels
    glDrawPixels(biWidth, biHeight, GL_BGR, GL_UNSIGNED_BYTE, image.data);

    glfwSwapBuffers(window);
    glfwPollEvents();
  }
  */
  glfwTerminate();
  invalidateImage(&image);
  //invalidateImage(&image1);



  return 0;
}