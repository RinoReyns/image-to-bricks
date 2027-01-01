package com.rinoreyns.imagetobricks

/** A build that failed; the message is the one the C++ command line would print (a wrong option value, a bad file). */
class ImageToBricksException(message: String) : RuntimeException(message)
